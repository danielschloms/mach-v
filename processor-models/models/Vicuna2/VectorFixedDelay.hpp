/**
 * @file
 * @brief Unpack delay of a register (batch) in V1 (memory port) and V2
 * (lanes): one cycle per word of a register. Mach-V port of
 * VectorFixedDelayV1/V2.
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
class VectorFixedDelayV2 : public VectorFixedDelay<vlane_width> {};

} // namespace perf::Vicuna2
