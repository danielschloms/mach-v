/**
 * @file
 * @brief Unpack delay of a register (batch) of an integer compare (vms*):
 * one cycle per word of a full register, also at fractional LMUL (the ALU
 * takes vs2 for 4 cycles at mf2 and mf4, calib_frac_lmul). At VLEN
 * 128, SEW 32 and LMUL 1 the ALU keeps the mask valid for 4 more cycles to
 * write the remaining mask bits (vproc_alu.sv, lmul1_cond), so the compare
 * takes 4 cycles longer (pattern calib_cmp_hold: next V2 instruction +4, result
 * +4).
 */

#pragma once

#include <cstdint>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

class VectorCmpDelay {
public:
  // Trace values: vtype
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    auto const lmul1_sew32 =
        vlen == 128 && sew(t.vtype) == 32 && vlmul(t.vtype) == 0;
    return vlen / vlane_width + (lmul1_sew32 ? lmul1_extra : 0);
  }

private:
  static constexpr uint64_t lmul1_extra = 4;
};

} // namespace perf::Vicuna2
