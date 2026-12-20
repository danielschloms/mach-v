/**
 * @file
 * @author Daniel Schloms
 * @brief Run loop of the interpreting simulator (mach-v-interpreted).
 *
 * Has the same interface as Dbt (dbt.hpp), so main() uses either one.
 */

#pragma once

#include <cpu/cpu.hpp>
#include <runner/options.hpp>

// The interface functions without anything to do are members nonetheless, as
// they are members of Dbt.
// NOLINTBEGIN(readability-convert-member-functions-to-static)
// cppcheck-suppress-begin functionStatic

class Interpreter {
public:
  Interpreter(CPU &cpu, [[maybe_unused]] JitOptions const &options)
      : cpu_(cpu) {}
  Interpreter(Interpreter const &) = delete;
  Interpreter(Interpreter &&) = delete;
  auto operator=(Interpreter const &) -> Interpreter & = delete;
  auto operator=(Interpreter &&) -> Interpreter & = delete;
  ~Interpreter() = default;

  /// Executes instructions until the CPU exits or an instruction fetch fails
  auto run() -> void;

  /// Time spent compiling on the execution thread: none
  [[nodiscard]] auto compile_time() const -> double { return 0.0; }

  /// Prints the statistics of the run loop: none
  auto print_stats([[maybe_unused]] double elapsed) const -> void {}

  /// Call before leaving main()
  auto finish() const -> void {}

private:
  CPU &cpu_;
};

// cppcheck-suppress-end functionStatic

// NOLINTEND(readability-convert-member-functions-to-static)
