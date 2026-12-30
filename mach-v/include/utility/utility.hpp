/**
 * @file
 * @author Daniel Schloms
 * @brief Small helpers: sign extension.
 */

#pragma once

#include <cstddef>
#include <isa/traits.hpp>

/// Sign extend the low @a width bits of @a value
constexpr auto sign_extend(isa::reg_t const value, size_t const width)
    -> isa::reg_t {
  auto const shift = (sizeof(value) << 3) - width;
  // NOLINTNEXTLINE(bugprone-signed-bitwise): an arithmetic shift
  return static_cast<isa::signed_reg_t>(value << shift) >> shift;
}
