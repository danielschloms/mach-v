/**
 * @file
 * @author Daniel Schloms
 * @brief This file provides the simulator program entry.
 */

#include <algorithm>
#include <architecture/riscv.hpp>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <decoder/decoder.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <jit/gccjit/gccjit.hpp>
#include <memory>
#include <mmu/mmu.hpp>
#include <periphery/clint/clint.hpp>
#include <periphery/serial/keyboard.hpp>
#include <periphery/serial/tohost.hpp>
#include <periphery/video/simplevideo.hpp>
#include <print>
#include <utility/utility.hpp>
#include <vector>

static_assert(std::endian::native == std::endian::little,
              "Only little endian machines are supported");

// --- Private constants ---

// For interpreted execution, after how many instructions is CLINT updated and
// checked?
// constexpr auto interrupt_interval = 20;

// --- Private globals ---

double comptime = 0.0f;
size_t jit_index = 0;
auto n_block_executions = std::vector<size_t>{0};
auto instruction_block_vector = std::vector<gccjit::InstructionBlock>{};
// JITs of blocks that have been built but not yet compiled. Indexed by block
// id. A block is compiled lazily, the first time it is re-entered, so cold
// blocks (which are never re-entered) are never compiled at all.
auto pending_jits = std::vector<std::unique_ptr<gccjit::GCCJIT>>{};

// --- Private function declarations ---

auto print_registers(CPU const &cpu) -> void;

auto handle_interrupts(CPU &cpu) -> void;

auto execute(CPU &cpu, gccjit::JITParent const &jit_parent) -> void;

// DBT-only functions
#ifndef INTERPRETED
auto finish_block(gccjit::GCCJIT &jit, CPU *cpu) -> void;

auto walk_block_chain(CPU &cpu, size_t block_id) -> size_t;

auto compile_pending_block(size_t const block_id) -> void;
#endif

// --- main ---

auto main(int argc, char **argv) -> int {
  if (argc != 2) {
    std::println("Usage: mach-v <elf_file>");
    return -1;
  }

  MMU::init();

  auto const start_load = std::chrono::steady_clock::now();
  auto const elf_path = std::filesystem::path(argv[1]);
  auto const entry_opt = load_elf(elf_path);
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
  // auto tohost = ToHostExit(0x80000000, "tohost");
  // MMU::register_device(&tohost);
  // auto video = SimpleVideo<640, 400>(0x80001000, "video");
  // MMU::register_device(&video);
  // auto keyboard = Keyboard(0x80002000, "keyboard");
  // MMU::register_device(&keyboard);

  auto jit_parent = gccjit::JITParent(cpu);
  auto const stop_setup = std::chrono::steady_clock::now();
  auto const elapsed_setup =
      std::chrono::duration<double>{stop_setup - start_setup}.count();
  std::println("[Main] Setup time: {:.4f} s", elapsed_setup);
  std::println("[Main] Starting execution");
  std::println("----------------------------------------");

  // Main execution loop
  auto const start_exec = std::chrono::steady_clock::now();
  execute(cpu, jit_parent);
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
               cuml_ct, comptime, (cuml_ct / comptime) * 100.0);
  auto const n_executed_blocks = std::ranges::count_if(
      n_block_executions.begin(), n_block_executions.end(),
      [](auto count) -> auto { return count > 0; });
  std::println("[Main] Executed blocks: {} of {}", n_executed_blocks,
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

  return cpu.exit_code;
}

// --- Private function definitions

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
  auto current_jit =
      gccjit::GCCJIT(jit_index, &jit_parent, &cpu, &instruction_block_vector);
  while (!cpu.exit) {
    // Outer execution loop, including decoding
#ifndef INTERPRETED
    while (true) {
      // Inner, JIT-only loop
      auto const it = cpu.pc_target_map.find(cpu.pc);
      if (it == cpu.pc_target_map.end()) {
        break;
      }
      auto const cur_block_id = it->second;
      // If a block is currently being built, finish it and directly chain it
      // to this block
      if (current_jit.initialized) {
        finish_block(current_jit, &cpu);
      }
      auto &cur = instruction_block_vector[cur_block_id];
      // Compile if block is not already compiled
      if (!cur.is_compiled) {
        compile_pending_block(cur_block_id);
      }
      cur.f(cpu.pc);
      n_block_executions[cur_block_id]++;
    }
#endif

    // No block found? Decode
    // Fetch instruction
    Instruction instruction = 0;
    if (!MMU::fetch(cpu.pc, instruction)) {
      // TODO: should trap
      // std::println("[Main] Error, instruction access fault");
      break;
    }
    cpu.instruction_count++;
    decode(cpu, current_jit, instruction);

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
auto finish_block(gccjit::GCCJIT &jit, CPU *cpu) -> void {
  // The block is finished, but compilation is deferred. Store the JIT so it can
  // be compiled lazily when the block is first re-entered.
  auto const id = jit.index;
  auto const *const parent = jit.parent;
  if (pending_jits.size() <= id) {
    pending_jits.resize(id + 1);
  }
  pending_jits[id] = std::make_unique<gccjit::GCCJIT>(std::move(jit));

  // Create a placeholder block (marked not-yet-compiled). The real block is
  // filled in by compile_pending_block when it is first dispatched to.
  n_block_executions.push_back(0);
  instruction_block_vector.push_back(gccjit::InstructionBlock{
      .is_compiled = false, .id = id, .f = nullptr, .jit_result = nullptr});

  // Create a new JIT context for the next block.
  jit = gccjit::GCCJIT(++jit_index, parent, cpu, &instruction_block_vector);
}

auto compile_pending_block(size_t const block_id) -> void {
  auto &block = instruction_block_vector[block_id];
  auto &cached_jit = *pending_jits[block_id];
  block = cached_jit.compile();
  comptime += block.comptime;
  pending_jits[block_id].reset(nullptr);
}
#endif