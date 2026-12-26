/**
 * @file
 * @author Daniel Schloms
 * @brief The real-time clock of the machine.
 */

#pragma once

#include <chrono>
#include <cstdint>
#include <ratio>

namespace machine {

/// Ticks of the clock per second (as in Spike and the virt machine of QEMU)
inline constexpr auto clock_frequency = 10'000'000;

/// Ticks since the clock was read for the first time. It follows the host's
/// clock, so it differs between runs.
inline auto read_clock() -> uint64_t {
  using Ticks = std::chrono::duration<uint64_t, std::ratio<1, clock_frequency>>;
  using Clock = std::chrono::steady_clock;
  static auto const start = Clock::now();
  return std::chrono::duration_cast<Ticks>(Clock::now() - start).count();
}

} // namespace machine
