/**
 * @file
 * @author Daniel Schloms
 * @brief Optional performance estimation (CMake option PERF_MODEL).
 *
 * With MACHV_PERF, the model generated from a CorePerfDSL description by
 * M2-ISA-R-Perf (backend machv_jit) is included. The decoder calls
 * MACHV_PERF_HOOK(<insn>) before every instruction it executes, which runs the
 * instruction's scheduling function in the interpreter and, while a block is
 * translated, makes GCCJIT::prelude() emit it into the instruction's block.
 * Without MACHV_PERF, the hook is empty.
 */

#pragma once

#ifdef MACHV_PERF
#include <cstdio>
#include <cstdlib>
#include <perf_model.hpp>
#include <print>
#include <string_view>
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): builds the InsnId from the
// name
#define MACHV_PERF_HOOK(name) perf::on<InsnId::i_##name>(cpu, jit, insn)

namespace perf {

/**
 * @brief With MACHV_PERF_TRACE (CMake option PERF_TRACE), writes the timing
 * variables of the primary stages and the PC after each instruction to the file
 * named by the environment variable MACHV_PERF_TRACE. A name ending in ".csv"
 * gets the CSV format of the ETISS performance estimator (plus a PC column),
 * any other name the compact binary format (perf/trace_format.hpp).
 */
inline auto trace_begin() -> void {
#ifdef MACHV_PERF_TRACE
  if (auto const *const path = std::getenv("MACHV_PERF_TRACE");
      path != nullptr) {
    trace_file = std::fopen(path, "wb");
    if (trace_file == nullptr) {
      std::println(stderr, "[Perf] Cannot open trace file {}", path);
      return;
    }
    trace_binary = !std::string_view(path).ends_with(".csv");
    if (trace_binary) {
      trace_writer.header(trace_file, State::trace_names);
    } else {
      std::println(trace_file, "{}", State::trace_header);
    }
  }
#endif
}

inline auto trace_end() -> void {
#ifdef MACHV_PERF_TRACE
  if (trace_file != nullptr) {
    std::fclose(trace_file);
    trace_file = nullptr;
  }
#endif
}

} // namespace perf
#else
/// Runs the performance model before instruction @a name (no-op without
/// MACHV_PERF)
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): see above
#define MACHV_PERF_HOOK(name) ((void)0)
#endif
