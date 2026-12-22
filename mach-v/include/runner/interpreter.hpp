/**
 * @file
 * @author Daniel Schloms
 * @brief Run loop of the interpreting simulator (mach-v-interpreted).
 */

#pragma once

#include <cpu/cpu.hpp>
#include <runner/options.hpp>

// The interface functions without anything to do are members nonetheless, as
// they are members of Dbt.
// NOLINTBEGIN(readability-convert-member-functions-to-static)
// cppcheck-suppress-begin functionStatic

/// Run loop of the interpreter: threaded dispatch through the decode cache.
/// Same interface as Dbt, so main() uses either one.
class Interpreter {
public:
  /// @a options are ignored
  Interpreter(CPU &cpu, [[maybe_unused]] JitOptions const &options)
      : cpu_(cpu) {}
  Interpreter(Interpreter const &) = delete;
  Interpreter(Interpreter &&) = delete;
  auto operator=(Interpreter const &) -> Interpreter & = delete;
  auto operator=(Interpreter &&) -> Interpreter & = delete;
  ~Interpreter() = default;

  /// Executes instructions until an instruction fetch fails, and returns with
  /// the PC at the failing address. The guest exits through
  /// machine::request_exit(), which does not return.
  auto run() -> void;

  /// Time spent compiling on the execution thread: none
  [[nodiscard]] auto compile_time() const -> double { return 0.0; }

  /// Prints the statistics of the run loop: none
  auto print_stats([[maybe_unused]] double elapsed) const -> void {}

private:
  CPU &cpu_;
};

// cppcheck-suppress-end functionStatic

// NOLINTEND(readability-convert-member-functions-to-static)
