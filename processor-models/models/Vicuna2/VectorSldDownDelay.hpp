/**
 * @file
 * @brief Slide unit delay of down slides (vslidedown, vslide1down), per
 * register (batch). Down slides need one extra register read phase (2 cycles
 * per batch). Before the first result word, the slide unit additionally skips
 * the 32 bit words the slide offset (amount * SEW / 8 bytes) starts into, at
 * most all but one word of the register group. Measured against the RTL
 * (load_sld_store): offset 1..3 bytes: +0, 4..7: +1, 10: +2, 12: +3.
 * Mach-V port of Vicuna2::VectorSldDownDelay.
 */

#pragma once

#include <algorithm>
#include <cstdint>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

class VectorSldDownDelay {
public:
  // Trace values: vtype, sldOffset, batch
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    return base_delay + (t.batch == 0 ? skipped_words(t) : 0);
  }

private:
  static constexpr uint64_t base_delay = 2;

  template <typename T> static auto skipped_words(T const &t) -> uint64_t {
    uint64_t const sew_bytes = uint64_t{1} << ((t.vtype >> 3) & 0b11);
    uint64_t const regs = lmul(t.vtype);
    uint64_t const group_words = regs * vlen / vmem_width;
    // Offsets beyond the register group behave like the largest one
    uint64_t const offset = std::min<uint64_t>(t.sldOffset, vlen * regs);
    return std::min<uint64_t>(offset * sew_bytes / 4, group_words - 1);
  }
};

} // namespace perf::Vicuna2
