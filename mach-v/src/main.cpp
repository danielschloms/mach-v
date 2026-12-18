/**
 * @file
 * @author Daniel Schloms
 * @brief This file provides the simulator program entry: it sets up the
 * machine, runs it (runner/interpreter.hpp or runner/dbt.hpp) and prints the
 * statistics.
 */

#include <architecture/riscv.hpp>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <decoder/decoder.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <memory>
#include <mmu/mmu.hpp>
#include <optional>
#include <perf/perf.hpp>
#include <periphery/clint/clint.hpp>
#include <periphery/serial/keyboard.hpp>
#include <periphery/serial/tohost.hpp>
#include <periphery/video/simplevideo.hpp>
#include <print>
#include <runner/options.hpp>
#include <span>
#include <string_view>
#include <system_error>
#include <utility/utility.hpp>
#ifdef INTERPRETED
#include <runner/interpreter.hpp>
using Runner = Interpreter;
#else
#include <runner/dbt.hpp>
using Runner = Dbt;
#endif

static_assert(std::endian::native == std::endian::little,
              "Only little endian machines are supported");

// --- Private types ---

// Command line options
struct Options {
  std::filesystem::path elf_path;
  // Ignored by the interpreter
  JitOptions jit;
};

// --- Private function declarations ---

// Prints the usage and returns std::nullopt if the arguments are invalid.
auto parse_args(int argc, char **argv) -> std::optional<Options>;

auto print_registers(CPU const &cpu) -> void;

auto handle_interrupts(CPU &cpu) -> void;

// --- main ---

auto main(int argc, char **argv) -> int {
  auto const options_opt = parse_args(argc, argv);
  if (!options_opt) {
    return -1;
  }
  auto const &options = *options_opt;

  MMU::init();
  decode_cache_init();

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

  auto runner = Runner(cpu, options.jit);
  auto const stop_setup = std::chrono::steady_clock::now();
  auto const elapsed_setup =
      std::chrono::duration<double>{stop_setup - start_setup}.count();
  std::println("[Main] Setup time: {:.4f} s", elapsed_setup);
  std::println("[Main] Starting execution");
  std::println("----------------------------------------");

  auto const start_exec = std::chrono::steady_clock::now();
#ifdef MACHV_PERF
  perf::trace_begin();
#endif
  runner.run();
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
  runner.print_stats(elapsed_exec);

  auto const million_instructions =
      static_cast<double>(cpu.instruction_count) / 1'000'000.0;
  std::println("[Main] {:.4f} MIPS", million_instructions / elapsed_exec);
  std::println("[Main] {:.4f} SIM MIPS",
               million_instructions / (elapsed_exec - runner.compile_time()));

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

  runner.finish();
  return cpu.exit_code;
}

// --- Private function definitions ---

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
      options.jit.sync_compile = true;
      args = args.subspan(1);
    } else if (arg.size() == 3 && arg.starts_with("-O") && arg[2] >= '0' &&
               arg[2] <= '3') {
      options.jit.opt_level = arg[2] - '0';
      args = args.subspan(1);
    } else if (arg == "-t") {
      auto const value = std::string_view{args[1]};
      auto const *const end = std::to_address(value.end());
      auto const [ptr, ec] = std::from_chars(
          std::to_address(value.begin()), end, options.jit.compile_threshold);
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
