/**
 * @file
 * @author Daniel Schloms
 * @brief Small helpers: sign extension.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>

/// Sign extend the low @a width bits of @a value
constexpr auto sign_extend(reg_t const value, size_t const width) -> reg_t {
  auto const shift = (sizeof(value) << 3) - width;
  // NOLINTNEXTLINE(bugprone-signed-bitwise): an arithmetic shift
  return static_cast<signed_reg_t>(value << shift) >> shift;
}
