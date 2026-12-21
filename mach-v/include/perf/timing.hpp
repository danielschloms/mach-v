/**
 * @file
 * @author Daniel Schloms
 * @brief Helpers for generated performance models (see include/perf/perf.hpp).
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace perf {

/**
 * @brief Timing variable of a stage with capacity N: the completion times of
 * the last N instructions that used it, the most recent one in v[0].
 */
template <size_t N> struct TimingBuffer {
  std::array<uint64_t, N> v{}; ///< Completion times, most recent first

  /// Add the completion time of an instruction, dropping the oldest
  auto push(uint64_t const time) -> void {
    for (size_t i = N - 1; i > 0; --i) {
      v[i] = v[i - 1];
    }
    v[0] = time;
  }
};

/**
 * @brief Sign-extends the lowest `bits` bits of `value` (for trace value
 * expressions, e.g. branch offsets).
 */
constexpr auto sext(uint64_t const value, unsigned const bits) -> uint64_t {
  auto const shift = 64U - bits;
  return static_cast<uint64_t>(static_cast<int64_t>(value << shift) >> shift);
}

/**
 * @brief a - b, saturating at 0 (negative delays and offsets).
 */
constexpr auto sat_sub(uint64_t const a, uint64_t const b) -> uint64_t {
  return a > b ? a - b : 0;
}

/**
 * @brief Completion time of a resource with an external model that becomes
 * ready at `ready`: model.schedule(t, ready) if the model implements it (start
 * time dependent resources, e.g. a shared port), else ready + getDelay(t).
 */
template <typename M, typename T>
auto complete(M &model, T const &trace, uint64_t const ready) -> uint64_t {
  if constexpr (requires { model.schedule(trace, ready); }) {
    return model.schedule(trace, ready);
  } else {
    return ready + model.getDelay(trace);
  }
}

} // namespace perf
