/**
 * @file
 * @brief Unpack delay of a register (batch) in V1 (memory port) and V2
 * (lanes): one cycle per word of a register. Mach-V port of
 * VectorFixedDelayV1/V2.
 *
 * V2 at fractional LMUL: single-width operands are shifted out of only
 * VLEN * LMUL bits, at least one word (vproc_vregunpack.sv, MF2/MF4/MF8 with
 * SHIFT_FULL_WIDTH; pattern calib_frac_lmul). Groups that set vFracShift.
 */

#pragma once

#include <cstdint>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

template <uint64_t width> class VectorFixedDelay {
public:
  static constexpr bool pure_delay = true;
  template <typename T> auto getDelay(T const & /*t*/) const -> uint64_t {
    return vlen / width;
  }
};

class VectorFixedDelayV1 : public VectorFixedDelay<vmem_width> {};

class VectorFixedDelayV2 {
public:
  static constexpr bool pure_delay = true;
  // Trace values: vFracShift
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    return v2_words(t.vFracShift);
  }
};

} // namespace perf::Vicuna2
