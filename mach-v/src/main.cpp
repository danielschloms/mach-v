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
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <decoder/decoder.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <machine/config.hpp>
#include <memory>
#include <mmu/mmu.hpp>
#include <optional>
#include <perf/perf.hpp>
#include <periphery/clint/clint.hpp>
#include <periphery/serial/tohost.hpp>
#include <print>
#include <runner/exit.hpp>
#include <runner/options.hpp>
#include <span>
#include <string_view>
#include <system_error>
#include <utility/utility.hpp>
#ifdef MACHV_VIDEO
#include <periphery/serial/keyboard.hpp>
#include <periphery/video/simplevideo.hpp>
#endif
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
  // End the simulation at the first trap
  bool stop_on_trap = false;
  // Ignored by the interpreter
  JitOptions jit;
};

// --- Private function declarations ---

// Prints the usage and returns std::nullopt if the arguments are invalid.
auto parse_args(int argc, char **argv) -> std::optional<Options>;

// Prints the usage, returns std::nullopt
auto usage() -> std::optional<Options>;

// Prints the statistics of the run (and the performance model), which took
// elapsed seconds
auto print_results(CPU const &cpu, Runner &runner, double elapsed) -> void;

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
  cpu.stop_on_trap = options.stop_on_trap;

  // Devices (machine/config.hpp), alive until the end of main
  auto tohost = ToHostExit(machine::tohost_address, "tohost");
  MMU::register_device(&tohost);
  // Unused if the machine has no CLINT
  [[maybe_unused]] auto clint = std::optional<Clint<1>>{};
  if constexpr (machine::clint.enabled) {
    auto cpus = std::to_array({&cpu});
    MMU::register_device(
        &clint.emplace(machine::clint.base_address, "clint", cpus));
  }
#ifdef MACHV_VIDEO
  auto video =
      std::optional<SimpleVideo<machine::video_width, machine::video_height>>{};
  if constexpr (machine::video.enabled) {
    MMU::register_device(&video.emplace(machine::video.base_address, "video"));
  }
  auto keyboard = std::optional<Keyboard>{};
  if constexpr (machine::keyboard.enabled) {
    MMU::register_device(
        &keyboard.emplace(machine::keyboard.base_address, "keyboard"));
  }
#endif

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
  machine::set_exit_hook([&cpu, &runner, start_exec] -> void {
#ifdef MACHV_PERF
    perf::trace_end();
#endif
    auto const stop_exec = std::chrono::steady_clock::now();
    print_results(
        cpu, runner,
        std::chrono::duration<double>{stop_exec - start_exec}.count());
  });
  runner.run();
  // The guest ends through a device or semihosting (request_exit()), run()
  // only returns after a fetch fault, with the PC that cannot be fetched.
  // TODO: should trap
  std::println(stderr, "[Main] Error, fetch fault at pc=0x{:x}", cpu.pc);
  machine::request_exit(machine::exit_code_fetch_fault);
}

// --- Private function definitions ---

auto usage() -> std::optional<Options> {
  std::println("Usage: mach-v [-O0|-O1|-O2|-O3] [-t <compile_threshold>] "
               "[-s] [--stop-on-trap] <elf_file>");
  return std::nullopt;
}

auto parse_args(int argc, char **argv) -> std::optional<Options> {
  auto options = Options{};
  auto args = std::span(argv, static_cast<size_t>(argc)).subspan(1);
  // All arguments but the last are options
  while (args.size() > 1) {
    auto const arg = std::string_view{args.front()};
    if (arg == "--stop-on-trap") {
      options.stop_on_trap = true;
      args = args.subspan(1);
    } else if (arg == "-s") {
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

// Not const: Dbt::print_stats() installs finished blocks
// cppcheck-suppress constParameterReference
auto print_results(CPU const &cpu, Runner &runner, double const elapsed)
    -> void {
  std::println("----------------------------------------");
  std::println("[Main] Done");
  std::println("[Main] Executed {} instructions in {:.4f} s ({:.4f} Million)",
               cpu.instruction_count, elapsed,
               static_cast<double>(cpu.instruction_count) / 1'000'000);
  runner.print_stats(elapsed);

  auto const million_instructions =
      static_cast<double>(cpu.instruction_count) / 1'000'000.0;
  std::println("[Main] {:.4f} MIPS", million_instructions / elapsed);
  std::println("[Main] {:.4f} SIM MIPS",
               million_instructions / (elapsed - runner.compile_time()));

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
}
