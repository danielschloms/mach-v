/**
 * @file
 * @brief Unpack delay of element-wise memory accesses (strided, segment and
 * indexed loads/stores). The Vicuna2 VLSU processes these one element per
 * memory access, always for VLMAX elements per field (independent of vl and
 * the mask). Measured against the RTL (32 bit memory port), an element costs
 *   word aligned:  1 cycle
 *   unaligned:     3 cycles (1 cycle less if it is the last element)
 * The number of unaligned addresses is traced as lsUnaligned = (count << 1) |
 * last unaligned. The total is split evenly over the batches, the remainder to
 * the first ones. Mach-V port of Vicuna2::VectorLSElmDelay.
 */

#pragma once

#include <cstdint>
// Computes the trace value lsUnaligned (TraceValueMapping)
#include <models/Vicuna2/TraceValues.hpp>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

class VectorLSElmDelay {
public:
  // Trace values: vtype, nf, lsUnaligned, batch, nb
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    return batch_share(total_delay(t), t.batch, t.nb);
  }

private:
  template <typename T> static auto total_delay(T const &t) -> uint64_t {
    auto const unaligned = t.lsUnaligned >> 1;
    auto const last_unaligned = t.lsUnaligned & 1;
    auto const elements = (t.nf + 1) * vlmax(t.vtype);
    return elements + 2 * unaligned - last_unaligned;
  }
};

} // namespace perf::Vicuna2
