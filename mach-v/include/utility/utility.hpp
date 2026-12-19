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

#ifdef PRINT_ASM
#define CPRINT(...) std::printf(__VA_ARGS__)
#else
#define CPRINT(...)
#endif

inline constexpr auto sign_extend(reg_t const value, size_t const width)
    -> reg_t {
  auto const shift = (sizeof(value) << 3) - width;
  return static_cast<signed_reg_t>(value << shift) >> shift;
}

inline constexpr auto is_power_of_2(uint64_t const value) -> bool {
  return (value & (value - 1)) == 0;
}

inline constexpr auto clear_bit_mask(unsigned bit) -> reg_t {
  return ~(1_reg << bit);
}

// Convenience suffixes

inline constexpr uint32_t operator""_u32(unsigned long long const val) {
  return static_cast<uint32_t>(val);
}

inline constexpr uint64_t operator""_u64(unsigned long long const val) {
  return static_cast<uint64_t>(val);
}

inline constexpr int32_t operator""_i32(unsigned long long const val) {
  return static_cast<int32_t>(val);
}

inline constexpr int64_t operator""_i64(unsigned long long const val) {
  return static_cast<int64_t>(val);
}