/**
 * @file
 * @brief Unpack delay of vcompress.vm (VELEM unit): 1 cycle per element
 * (VLMAX elements, like vrgather) plus 1 cycle per inactive element of the
 * selection mask vs1 (vcInactive), split evenly over the batches, the
 * remainder to the first ones. Mach-V port of Vicuna2::VectorCompressDelay.
 */

#pragma once

#include <cstdint>
// Computes the trace value vcInactive (TraceValueMapping)
#include <models/Vicuna2/TraceValues.hpp>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

class VectorCompressDelay {
public:
  // Trace values: vtype, vcInactive, batch, nb
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    return batch_share(vlmax(t.vtype) + t.vcInactive, t.batch, t.nb);
  }
};

} // namespace perf::Vicuna2
