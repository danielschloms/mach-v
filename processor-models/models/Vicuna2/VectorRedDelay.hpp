/**
 * @file
 * @brief Reduction unit delay (vredsum, vredmin/max), per register (batch).
 * One cycle per batch; after the last one the partial results within a
 * 32 bit word are reduced in log2(32 / SEW) further steps. Measured against
 * the RTL (load_red_store, calib_deplat): +2 at e8, +1 at e16, +0 at e32.
 * Mach-V port of Vicuna2::VectorRedDelay.
 */

#pragma once

#include <cstdint>

namespace perf::Vicuna2 {

class VectorRedDelay {
public:
  // Trace values: vtype, batch, nb
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    auto const is_last = t.batch + 1 >= t.nb;
    return 1 + (is_last ? word_reduction_steps(t.vtype) : 0);
  }

private:
  static auto word_reduction_steps(uint64_t const vtype) -> uint64_t {
    // vsew: 0 -> e8 (2 steps), 1 -> e16 (1 step), 2 -> e32 (0 steps)
    auto const vsew = (vtype >> 3) & 0b11;
    return vsew >= 2 ? 0 : 2 - vsew;
  }
};

} // namespace perf::Vicuna2
