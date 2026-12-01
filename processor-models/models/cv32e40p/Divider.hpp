/**
 * @file
 * @brief Latency of the CV32E40P divider, which depends on the number of
 * leading zeros of the divisor (inverted if negative, for signed divisions).
 * Mach-V port of SoftwareEvalLib's cv32e40p::DividerModel and
 * DividerUnsignedModel.
 */

#pragma once

#include <bit>
#include <cstdint>

namespace perf::cv32e40p {

template <bool is_signed> class Divider {
public:
  // Trace values: rs2_data
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    auto operand = static_cast<uint32_t>(t.rs2_data);
    bool const negative = is_signed && (operand & 0x80000000U) != 0;
    if (negative) {
      operand = ~operand;
    }
    auto const leading_zeros = static_cast<uint64_t>(std::countl_zero(operand));
    uint64_t const cycles =
        (operand == 0 || leading_zeros == 0) ? 31 : leading_zeros - 1;
    return cycles + (negative ? 0 : 1) + 3;
  }
};

} // namespace perf::cv32e40p
