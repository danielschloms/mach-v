/**
 * @file
 * @author Daniel Schloms
 * @brief Options of the run loops (see interpreter.hpp and dbt.hpp).
 */

#pragma once

#include <cstddef>

// Default of the compile threshold (option -t). Compiling a block costs
// about 10-50 ms, which only pays off for blocks that execute millions of
// instructions; interpreting a million instructions takes about 2-3 ms.
inline constexpr size_t default_compile_threshold = 1'000'000;
// Default JIT optimization level (option -O). O2 code is as fast as O3 code,
// but compiles about 25% faster.
inline constexpr int default_opt_level = 2;

/**
 * @brief Options of the DBT simulator, ignored by the interpreter.
 */
struct JitOptions {
  // Optimization level of the JIT compiler (-O<n>)
  int opt_level = default_opt_level;
  // A block is compiled once this many of its instructions were interpreted
  // (-t <n>)
  size_t compile_threshold = default_compile_threshold;
  // Compile blocks synchronously on the execution thread instead of on the
  // background thread (-s)
  bool sync_compile = false;
};
