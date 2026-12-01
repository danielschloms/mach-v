/**
 * @file
 * @brief Unpack delay of element-wise V2 units (vrgather): one cycle per
 * element of a register. Mach-V port of Vicuna2::VectorElmDelay.
 */

#pragma once

#include <cstdint>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

class VectorElmDelay {
public:
  // Trace values: vtype
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    return vlen / sew(t.vtype);
  }
};

} // namespace perf::Vicuna2
