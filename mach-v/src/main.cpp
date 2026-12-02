/**
 * @file
 * @author Daniel Schloms
 * @brief This file provides the simulator program entry.
 */

#include <algorithm>
#include <architecture/riscv.hpp>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <decoder/decoder.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <jit/gccjit/background_compiler.hpp>
#include <jit/gccjit/batch.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <memory>
#include <mmu/mmu.hpp>
#include <optional>
#include <perf/perf.hpp>
#include <periphery/clint/clint.hpp>
#include <periphery/serial/keyboard.hpp>
#include <periphery/serial/tohost.hpp>
#include <periphery/video/simplevideo.hpp>
#include <print>
#include <span>
#include <string_view>
#include <system_error>
#include <utility/utility.hpp>
#include <vector>

static_assert(std::endian::native == std::endian::little,
              "Only little endian machines are supported");

// --- Private constants ---

// For interpreted execution, after how many instructions is CLINT updated and
// checked?
// constexpr auto interrupt_interval = 20;

// Default of the compile threshold (option -t). Compiling a block costs
// about 10-50 ms, which only pays off for blocks that execute millions of
// instructions; interpreting a million instructions takes about 2-3 ms.
constexpr size_t default_compile_threshold = 1'000'000;
// Default JIT optimization level (option -O). O2 code is as fast as O3 code,
// but compiles about 25% faster.
constexpr int default_opt_level = 2;

// --- Private types ---

// Command line options. The JIT options (all but elf_path) are ignored by the
// interpreter.
struct Options {
  std::filesystem::path elf_path;
  // Optimization level of the JIT compiler (-O<n>)
  int opt_level = default_opt_level;
  // See compile_threshold (-t <n>)
  size_t compile_threshold = default_compile_threshold;
  // Compile blocks synchronously on the execution thread instead of on the
  // background thread (-s)
  bool sync_compile = false;
};

// --- Private globals ---

double comptime = 0.0f;
size_t jit_index = 0;
auto n_block_executions = std::vector<size_t>{0};
#ifndef INTERPRETED
// Number of instructions interpreted inside each (not yet compiled) block.
auto interpreted_instructions = std::vector<size_t>{0};
// A block is compiled once this many of its instructions were interpreted.
// Can be set with the -t command line option.
size_t compile_threshold = default_compile_threshold;
// Most instructions of a known block interpreted at once (threaded dispatch)
// before the run loop checks for compiled blocks again
constexpr size_t max_dispatch_budget = 1024;
// Compiles blocks off the execution thread. If null (option -s),
// blocks are compiled synchronously on the execution thread.
auto background_compiler = std::unique_ptr<gccjit::BackgroundCompiler>{};
#endif
auto instruction_block_vector = std::vector<gccjit::InstructionBlock>{};
#ifndef INTERPRETED
// Blocks are recorded into the current batch, one libgccjit context for many
// blocks. Once blocks are hot (see compile_threshold), the batch is compiled
// at once (when the background compiler is idle), so the fixed cost of a
// compilation is shared. Blocks of the batch that are not hot are dropped
// without being compiled, and recorded again once they are hot.
enum class BlockState : uint8_t {
  recorded,    // in the current batch, not hot (yet)
  hot,         // in the current batch, compiled with it
  submitted,   // compiling or compiled
  dropped,     // not hot when its batch was compiled
  dropped_hot, // dropped, then hot: recorded again when entered at its start
  replaced,    // dropped, then recorded again as a new block
};
struct Batch {
  gcc_jit_context *context = nullptr;
  std::vector<std::unique_ptr<gccjit::GCCJIT>> jits;
  size_t n_hot = 0;
};
// Indexed by block id
auto block_states = std::vector<BlockState>{};
auto block_pcs = std::vector<std::vector<reg_t>>{};
auto current_batch = Batch{};
gccjit::JITParent const *jit_parent_ptr = nullptr;
// The next finished block is a dropped block that became hot
bool next_block_hot = false;
#endif

// --- Private function declarations ---

// Prints the usage and returns std::nullopt if the arguments are invalid.
auto parse_args(int argc, char **argv) -> std::optional<Options>;

auto print_registers(CPU const &cpu) -> void;

auto handle_interrupts(CPU &cpu) -> void;

auto execute(CPU &cpu, gccjit::JITParent const &jit_parent) -> void;

// DBT-only functions
#ifndef INTERPRETED
auto step(CPU &cpu, gccjit::GCCJIT &jit) -> bool;

auto finish_block(gccjit::GCCJIT &jit, CPU *cpu) -> void;

auto new_batch() -> void;

// Compile the current batch if it has hot blocks and the background compiler
// (if any) is idle. current_jit must not have recorded anything.
auto maybe_submit_batch(gccjit::GCCJIT &current_jit) -> void;

// A dropped block became hot: forget it, so it is recorded again
auto rerecord_block(CPU &cpu, size_t block_id) -> void;

auto install_compiled_blocks() -> void;
#endif

// --- main ---

auto main(int argc, char **argv) -> int {
  auto const options_opt = parse_args(argc, argv);
  if (!options_opt) {
    return -1;
  }
  auto const &options = *options_opt;

  MMU::init();
  decode_cache_init();
#ifndef INTERPRETED
  compile_threshold = options.compile_threshold;
#endif

  auto const start_load = std::chrono::steady_clock::now();
  auto const entry_opt = load_elf(options.elf_path);
  auto const stop_load = std::chrono::steady_clock::now();
  if (!entry_opt) {
    return -1;
  }
  auto const entry = entry_opt.value();
  auto const elapsed_load =
      std::chrono::duration<double>{stop_load - start_load}.count();
  std::println("[Main] ELF load time: {:.4f} s", elapsed_load);

  auto const start_setup = std::chrono::steady_clock::now();
  auto cpu = CPU(entry);
  // auto cpus = std::to_array({&cpu});

  // auto clint = Clint(0x90000000, "clint", cpus);
  // MMU::register_device(&clint);
  auto tohost = ToHostExit(0x80000000, "tohost");
  MMU::register_device(&tohost);
  // auto video = SimpleVideo<640, 400>(0x80001000, "video");
  // MMU::register_device(&video);
  // auto keyboard = Keyboard(0x80002000, "keyboard");
  // MMU::register_device(&keyboard);

  auto jit_parent = gccjit::JITParent(cpu, options.opt_level);
#ifndef INTERPRETED
  if (!options.sync_compile) {
    background_compiler = std::make_unique<gccjit::BackgroundCompiler>();
  }
  std::println("[Main] JIT optimization level: O{}, compile threshold: {}, "
               "{} compilation",
               options.opt_level, compile_threshold,
               options.sync_compile ? "synchronous" : "background");
#endif
  auto const stop_setup = std::chrono::steady_clock::now();
  auto const elapsed_setup =
      std::chrono::duration<double>{stop_setup - start_setup}.count();
  std::println("[Main] Setup time: {:.4f} s", elapsed_setup);
  std::println("[Main] Starting execution");
  std::println("----------------------------------------");

  // Main execution loop
  auto const start_exec = std::chrono::steady_clock::now();
#ifdef MACHV_PERF
  perf::trace_begin();
#endif
  execute(cpu, jit_parent);
#ifdef MACHV_PERF
  perf::trace_end();
#endif
  auto const stop_exec = std::chrono::steady_clock::now();

  auto const elapsed_exec =
      std::chrono::duration<double>{stop_exec - start_exec}.count();

  std::println("----------------------------------------");
  std::println("[Main] Done");
  std::println("[Main] Executed {} instructions in {:.4f} s ({:.4f} Million)",
               cpu.instruction_count, elapsed_exec,
               static_cast<double>(cpu.instruction_count) / 1'000'000);

#ifndef INTERPRETED
  std::println("[Main] Created {} blocks", jit_index);
  std::println("[Main] Compilation time: {:.4f} s", comptime);
  auto const background_comptime =
      background_compiler ? background_compiler->compile_time() : 0.0;
  if (background_compiler) {
    std::println("[Main] Background compilation time: {:.4f} s",
                 background_comptime);
  }
  std::println("[Main] Simulation time: {:.4f} s", elapsed_exec - comptime);
  size_t total_block_executions = 0;
  double cuml_ct = 0.0;
  for (size_t i = 0; i < n_block_executions.size(); ++i) {
    if (n_block_executions[i] == 0) {
      continue;
    }
    auto const block = instruction_block_vector[i];
    cuml_ct += block.comptime;
    total_block_executions += n_block_executions[i];
  }
  std::println("[Main] Total compiled blocks executed: {}",
               total_block_executions);
  std::println("[Main] Executed blocks took {:.4f} s out of {:.4f} s of total "
               "block compilation time ({:.2f} %)",
               cuml_ct, comptime + background_comptime,
               (cuml_ct / (comptime + background_comptime)) * 100.0);
  auto const n_executed_blocks = std::ranges::count_if(
      n_block_executions.begin(), n_block_executions.end(),
      [](auto count) -> auto { return count > 0; });
  std::println("[Main] Executed blocks: {} of {}", n_executed_blocks,
               instruction_block_vector.size());
  // Blocks whose background compilation finished after their last dispatch
  // have not been installed yet, but count as compiled
  if (background_compiler) {
    install_compiled_blocks();
  }
  auto const n_compiled_blocks = std::ranges::count_if(
      instruction_block_vector,
      [](auto const &block) -> bool { return block.is_compiled; });
  std::println("[Main] Compiled blocks: {} of {}", n_compiled_blocks,
               instruction_block_vector.size());
#endif

  auto const mips_raw =
      (static_cast<double>(cpu.instruction_count) / 1'000'000.0F) /
      elapsed_exec;

  auto const mips_sim =
      (static_cast<double>(cpu.instruction_count) / 1'000'000.0F) /
      (elapsed_exec - comptime);

  std::println("[Main] {:.4f} MIPS", mips_raw);
  std::println("[Main] {:.4f} SIM MIPS", mips_sim);

#ifdef MACHV_PERF
  auto const cycles = perf::state.cycles();
  std::println("[Perf] Model: {}", perf::variant_name);
  std::println("[Perf] Estimated cycles: {}", cycles);
  std::println("[Perf] CPI: {:.4f}",
               cpu.instruction_count == 0
                   ? 0.0
                   : static_cast<double>(cycles) /
                         static_cast<double>(cpu.instruction_count));
#endif

#ifndef INTERPRETED
  // A batch that is still compiling is of no use anymore, and waiting for it
  // can take longer than the whole simulation. So exit right away, without
  // joining the compiler thread (which is inside libgccjit) or running static
  // destructors.
  if (background_compiler && !background_compiler->idle()) {
    std::fflush(stdout);
    std::fflush(stderr);
    std::_Exit(cpu.exit_code);
  }
  background_compiler.reset();
#endif

  return cpu.exit_code;
}

// --- Private function definitions

auto parse_args(int argc, char **argv) -> std::optional<Options> {
  auto const usage = []() -> std::optional<Options> {
    std::println("Usage: mach-v [-O0|-O1|-O2|-O3] [-t <compile_threshold>] "
                 "[-s] <elf_file>");
    return std::nullopt;
  };
  auto options = Options{};
  auto args = std::span(argv, static_cast<size_t>(argc)).subspan(1);
  // All arguments but the last are options
  while (args.size() > 1) {
    auto const arg = std::string_view{args.front()};
    if (arg == "-s") {
      options.sync_compile = true;
      args = args.subspan(1);
    } else if (arg.size() == 3 && arg.starts_with("-O") && arg[2] >= '0' &&
               arg[2] <= '3') {
      options.opt_level = arg[2] - '0';
      args = args.subspan(1);
    } else if (arg == "-t") {
      auto const value = std::string_view{args[1]};
      auto const *const end = std::to_address(value.end());
      auto const [ptr, ec] = std::from_chars(std::to_address(value.begin()),
                                             end, options.compile_threshold);
      if (ec != std::errc{} || ptr != end) {
        return usage();
      }
      args = args.subspan(2);
    } else {
      return usage();
    }
  }
  if (args.size() != 1 || std::string_view{args.front()}.starts_with('-')) {
    return usage();
  }
  options.elf_path = args.front();
  return options;
}

auto print_registers(CPU const &cpu) -> void {
  for (size_t i = 0; i < cpu.registers.size(); ++i) {
    std::println("X[{}] ({}) = {{ 0x{:x} | {} | {} }}", i, abi_name_table[i],
                 cpu.registers[i], cpu.registers[i],
                 static_cast<int32_t>(cpu.registers[i]));
  }
}

auto handle_interrupts(CPU &cpu) -> void {
  // Return if machine interrupts are disabled
  if (((cpu.csrs[mstatus] >> mstatus_mie) & 1) == 0U) {
    return;
  }

  // Currently only timer interrupt is considered (mip.MTI)
  if ((cpu.csrs[mip] & (1U << mti)) != 0U) {
    // Set previous machine interrupt enable bit if machine interrupts are
    // enabled, i.e. set mstatus.MPIE bit if mstatus.MIE is set
    cpu.csrs[mstatus] &= clear_bit_mask(mstatus_mpie);
    auto const mie_bit = cpu.csrs[mstatus] & (1_reg << mstatus_mie);
    cpu.csrs[mstatus] |= mie_bit << (mstatus_mpie - mstatus_mie);
    // Disable global machine interrupt enable, i.e. clear mstatus.MIE
    cpu.csrs[mstatus] &= clear_bit_mask(mstatus_mie);
    cpu.csrs[mepc] = cpu.pc;
    cpu.csrs[mcause] = m_machine_timer_interrupt;
    cpu.write_pc_abs(cpu.csrs[mtvec]);
  }
}

auto execute(CPU &cpu, gccjit::JITParent const &jit_parent) -> void {
#ifndef INTERPRETED
  jit_parent_ptr = &jit_parent;
  new_batch();
  auto current_jit =
      gccjit::GCCJIT(jit_index, &jit_parent, &cpu, &instruction_block_vector,
                     current_batch.context);
  auto disabled_jit = gccjit::GCCJIT(gccjit::GCCJIT::DisabledTag{});
#else
  auto current_jit =
      gccjit::GCCJIT(jit_index, &jit_parent, &cpu, &instruction_block_vector);
#endif
#if defined(INTERPRETED) && !defined(PRINT_ASM) && !defined(INTERRUPTS)
  // Local copies, so they can stay in registers across handler calls
  auto const cache_base = decode_cache.base;
  auto const cache_size = decode_cache.size;
  auto *const cache_entries = decode_cache.entries;
#endif
  while (!cpu.exit) {
    // Outer execution loop, including decoding
#ifndef INTERPRETED
    while (!cpu.exit) {
      // Inner, JIT-only loop
      auto const cur_block_id = cpu.pc_target_map.find(cpu.pc);
      if (cur_block_id == PcTargetMap::npos) {
        break;
      }
      // If a block is currently being built, finish it and directly chain it
      // to this block
      if (current_jit.initialized) {
        finish_block(current_jit, &cpu);
      }
      auto &cur = instruction_block_vector[cur_block_id];
      if (!cur.is_compiled && background_compiler &&
          background_compiler->has_results()) {
        install_compiled_blocks();
      }
      if (!cur.is_compiled) {
        // Tiered execution: compiling a block is very expensive compared to
        // interpreting it, so a known block is interpreted (without recording
        // it again) until it has proven to be hot. With background
        // compilation, it is also interpreted until its compilation is done.
        auto &state = block_states[cur_block_id];
        auto &count = interpreted_instructions[cur_block_id];
        // Record a hot dropped block again from its start, so it is not split
        // into pieces. If it is not entered there, from where it is entered.
        if (state == BlockState::dropped_hot &&
            (cpu.pc == block_pcs[cur_block_id].front() ||
             count >= 2 * compile_threshold)) {
          rerecord_block(cpu, cur_block_id);
          break;
        }
        maybe_submit_batch(current_jit);
        if (!cur.is_compiled) {
          // Interpret the block with threaded dispatch, but stop once it may
          // become hot, so the state change is not delayed
          auto const counting =
              state == BlockState::recorded || state == BlockState::dropped;
          auto const until_hot =
              counting && count < compile_threshold
                  ? compile_threshold - count
                  : max_dispatch_budget;
          disabled_jit.dispatch_block = cur_block_id;
          disabled_jit.dispatch_budget =
              std::min(until_hot, max_dispatch_budget) - 1;
          auto const before = cpu.instruction_count;
          if (!step(cpu, disabled_jit)) {
            return;
          }
          disabled_jit.dispatch_budget = 0;
          count += cpu.instruction_count - before;
          if (counting && count >= compile_threshold) {
            if (state == BlockState::recorded) {
              state = BlockState::hot;
              ++current_batch.n_hot;
            } else {
              state = BlockState::dropped_hot;
            }
          }
          continue;
        }
      }
      cur.f(cpu.pc);
      n_block_executions[cur_block_id]++;
    }
    if (cpu.exit) {
      break;
    }
#endif

#if defined(INTERPRETED) && !defined(PRINT_ASM) && !defined(INTERRUPTS)
    // Fast path: instructions from immutable code are decoded only once
    if (auto const offset = cpu.pc - cache_base;
        offset < cache_size && (offset & 1U) == 0U) [[likely]] {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
      auto &entry = cache_entries[offset >> 1U];
      if (entry.handler == nullptr) [[unlikely]] {
        if (!MMU::fetch(cpu.pc, entry.insn)) {
          break;
        }
        entry.handler = decode_lookup(entry.insn);
      }
      cpu.instruction_count++;
      entry.handler(cpu, current_jit, entry.insn);
      continue;
    }
#endif

    // No block found? Decode (and in DBT mode, translate)
#ifndef INTERPRETED
    if (!step(cpu, current_jit)) {
      // TODO: should trap
      break;
    }
#else
    Instruction instruction = 0;
    if (!MMU::fetch(cpu.pc, instruction)) {
      // TODO: should trap
      // std::println("[Main] Error, instruction access fault");
      break;
    }
    cpu.instruction_count++;
    decode(cpu, current_jit, instruction);
#endif

#ifdef PRINT_ASM
#ifdef PRINT_RW
    std::print("{}", cpu.reads);
    cpu.reads = "";
#endif
    std::println("{}", cpu.asm_string);
#ifdef PRINT_RW
    std::print("{}", cpu.writes);
    cpu.writes = "";
    std::println("==========");
#endif
#endif

#ifdef INTERRUPTS
    if (!(cpu.instruction_count % interrupt_interval)) {
      // TODO: very expensive
      clint.update();
      handle_interrupts(cpu);
    }
#endif

#ifndef INTERPRETED
    if (current_jit.done && current_jit.initialized) {
      finish_block(current_jit, &cpu);
    }
#endif
  }
}

// DBT-only functions
#ifndef INTERPRETED
/**
 * @brief Fetch, decode and execute (and translate, if @a jit records) the
 * instruction at the PC. Instructions of immutable code are decoded only once,
 * through the decode cache. Returns false on a fetch fault.
 */
auto step(CPU &cpu, gccjit::GCCJIT &jit) -> bool {
#ifndef PRINT_ASM
  // With PRINT_ASM, decode() also starts the trace line, so it is always used
  if (auto const offset = cpu.pc - decode_cache.base;
      offset < decode_cache.size && (offset & 1U) == 0U) [[likely]] {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    auto &entry = decode_cache.entries[offset >> 1U];
    if (entry.handler == nullptr) [[unlikely]] {
      if (!MMU::fetch(cpu.pc, entry.insn)) {
        return false;
      }
      entry.handler = decode_lookup(entry.insn);
    }
    cpu.instruction_count++;
    entry.handler(cpu, jit, entry.insn);
    return true;
  }
#endif
  Instruction instruction = 0;
  if (!MMU::fetch(cpu.pc, instruction)) {
    return false;
  }
  cpu.instruction_count++;
  decode(cpu, jit, instruction);
  return true;
}

auto finish_block(gccjit::GCCJIT &jit, CPU *cpu) -> void {
  // The block is finished, but compilation is deferred until it is hot. It
  // stays in the current batch until the batch is compiled.
  auto const id = jit.index;
  auto const *const parent = jit.parent;
  n_block_executions.push_back(0);
  interpreted_instructions.push_back(0);
  instruction_block_vector.push_back(gccjit::InstructionBlock{
      .is_compiled = false, .id = id, .f = nullptr, .jit_result = nullptr});
  if (block_states.size() <= id) {
    block_states.resize(id + 1);
    block_pcs.resize(id + 1);
  }
  block_states[id] = next_block_hot ? BlockState::hot : BlockState::recorded;
  if (next_block_hot) {
    ++current_batch.n_hot;
    next_block_hot = false;
  }
  for (auto const &info : jit.block_vector) {
    block_pcs[id].push_back(info.target_pc);
  }
  current_batch.jits.push_back(
      std::make_unique<gccjit::GCCJIT>(std::move(jit)));

  // The next block is recorded into the same batch
  jit = gccjit::GCCJIT(++jit_index, parent, cpu, &instruction_block_vector,
                       current_batch.context);
}

auto new_batch() -> void {
  current_batch = Batch{
      .context = gcc_jit_context_new_child_context(jit_parent_ptr->context),
      .jits = {},
      .n_hot = 0,
  };
}

auto maybe_submit_batch(gccjit::GCCJIT &current_jit) -> void {
  if (current_batch.n_hot == 0 ||
      (background_compiler && !background_compiler->idle())) {
    return;
  }
  auto const start = std::chrono::steady_clock::now();

  // Hot blocks are compiled (and may call each other directly), the others
  // are dropped. All blocks have to be finalized, as the context must be valid
  auto targets = gccjit::BatchTargets{};
  for (auto const &jit : current_batch.jits) {
    if (block_states[jit->index] == BlockState::hot) {
      targets.emplace(jit->index, jit->function);
    }
  }
  auto job = gccjit::CompileJob{.context = current_batch.context, .blocks = {}};
  for (auto const &jit : current_batch.jits) {
    jit->finalize(targets);
    auto &state = block_states[jit->index];
    if (state == BlockState::hot) {
      jit->make_wrapper();
      job.blocks.push_back({.id = jit->index, .name = jit->name});
      state = BlockState::submitted;
    } else {
      state = BlockState::dropped;
    }
  }
  new_batch();
  current_jit.rebind(current_batch.context);

  if (background_compiler) {
    background_compiler->submit(std::move(job));
    return;
  }
  for (auto const &block : gccjit::compile_job(job)) {
    instruction_block_vector[block.id] = block;
  }
  comptime +=
      std::chrono::duration<double>{std::chrono::steady_clock::now() - start}
          .count();
}

auto rerecord_block(CPU &cpu, size_t const block_id) -> void {
  for (auto const pc : block_pcs[block_id]) {
    if (cpu.pc_target_map.find(pc) == block_id) {
      cpu.pc_target_map.erase(pc);
    }
  }
  // Recorded again from the current PC, then compiled with the next batch
  block_states[block_id] = BlockState::replaced;
  next_block_hot = true;
}

auto install_compiled_blocks() -> void {
  for (auto const &block : background_compiler->take_results()) {
    instruction_block_vector[block.id] = block;
  }
}
#endif