/**
 * @file
 * @author Daniel Schloms
 * @brief Small helpers: trace printing, sign extension and bit masks.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>

/// printf for the PRINT_ASM trace; without PRINT_ASM the arguments are not
/// evaluated
#ifdef PRINT_ASM
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define CPRINT(...) std::printf(__VA_ARGS__)
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define CPRINT(...)
#endif

/// Sign extend the low @a width bits of @a value
constexpr auto sign_extend(reg_t const value, size_t const width) -> reg_t {
  auto const shift = (sizeof(value) << 3) - width;
  // NOLINTNEXTLINE(bugprone-signed-bitwise): an arithmetic shift
  return static_cast<signed_reg_t>(value << shift) >> shift;
}

/// @a value is a power of 2 (or 0)
constexpr auto is_power_of_2(uint64_t const value) -> bool {
  return (value & (value - 1)) == 0;
}

/// All ones except @a bit
constexpr auto clear_bit_mask(unsigned bit) -> reg_t { return ~(1_reg << bit); }

// Integer literals of fixed width

/// A uint32_t literal
constexpr auto operator""_u32(unsigned long long const val) -> uint32_t {
  return static_cast<uint32_t>(val);
}

/// A uint64_t literal
constexpr auto operator""_u64(unsigned long long const val) -> uint64_t {
  return static_cast<uint64_t>(val);
}

/// A int32_t literal
constexpr auto operator""_i32(unsigned long long const val) -> int32_t {
  return static_cast<int32_t>(val);
}

/// A int64_t literal
constexpr auto operator""_i64(unsigned long long const val) -> int64_t {
  return static_cast<int64_t>(val);
}