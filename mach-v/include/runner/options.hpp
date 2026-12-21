/**
 * @file
 * @author Daniel Schloms
 * @brief Options of the run loops (see interpreter.hpp and dbt.hpp).
 */

#pragma once

#include <cstddef>

/// Default compile threshold (-t). Compiling a block costs about 10-50 ms, so
/// it pays off only for blocks that run millions of instructions; lower
/// thresholds also compile lukewarm blocks, which delay the hot ones. Tuned on
/// scaled embench.
inline constexpr size_t default_compile_threshold = 300'000;
/// Default JIT optimization level (-O). O2 code is as fast as O3 code and
/// compiles about 25% faster.
inline constexpr int default_opt_level = 2;

/// Options of the DBT simulator, ignored by the interpreter
struct JitOptions {
  int opt_level = default_opt_level; ///< JIT optimization level (`-O<n>`)
  /// Compile a block once this many of its instructions were interpreted
  /// (`-t <n>`)
  size_t compile_threshold = default_compile_threshold;
  /// Compile on the execution thread instead of in the background (-s)
  bool sync_compile = false;
};
