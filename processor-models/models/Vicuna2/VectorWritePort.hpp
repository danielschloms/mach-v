/**
 * @file
 * @brief Vicuna2 vector register write port (from SoftwareEvalLib's
 * VectorBatchHandModel::claimWritePort).
 */

#pragma once

#include <array>
#include <cstdint>

namespace perf::Vicuna2 {

/**
 * @brief The single vector register write port, shared by both pipelines
 * (RTL: VPORT_WR_CNT = 1, the oldest instruction wins). Instructions are
 * scheduled in program order, so an older one has always claimed its cycles
 * already. A write takes 1 cycle and the first free cycle at or after it.
 */
class VectorWritePort {
public:
  // Trace values: vdSkip (batches that write no register)
  template <typename T>
  auto schedule(T const &t, uint64_t const ready) -> uint64_t {
    auto cycle = ready + 1;
    if (t.vdSkip != 0) {
      return cycle;
    }
    while (is_busy(cycle)) {
      ++cycle;
    }
    busy_[cycle % horizon] = cycle + 1;
    return cycle;
  }

private:
  // Reservations further back than this are never checked again
  static constexpr uint64_t horizon = 4096;
  // busy_[c % horizon] == c + 1 if cycle c is taken
  std::array<uint64_t, horizon> busy_{};

  auto is_busy(uint64_t const cycle) const -> bool {
    return busy_[cycle % horizon] == cycle + 1;
  }
};

} // namespace perf::Vicuna2
