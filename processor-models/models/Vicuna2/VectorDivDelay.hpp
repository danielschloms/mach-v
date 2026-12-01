/**
 * @file
 * @brief Unpack delay of the vector divider: the elements of a register are
 * divided by (VLANE_WIDTH / 32) parallel 35 cycle dividers. Mach-V port of
 * Vicuna2::VectorDivDelay.
 */

#pragma once

#include <cstdint>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

class VectorDivDelay {
public:
  // Trace values: vtype
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    constexpr uint64_t divider_width = 32;
    constexpr uint64_t divider_cycles = 35;
    constexpr auto parallel_divisions = vlane_width / divider_width;
    auto const elements = vlen / sew(t.vtype);
    return elements / parallel_divisions * divider_cycles;
  }
};

} // namespace perf::Vicuna2
