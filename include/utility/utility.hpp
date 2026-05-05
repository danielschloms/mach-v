#pragma once

#include <cstdint>
#include <cstdio>

#ifdef PRINT_ASM
#define CPRINT(...) std::printf(__VA_ARGS__)
#else
#define CPRINT(...)
#endif

// Convenience suffixes
inline constexpr uint32_t operator""_u32(unsigned long long val) {
  return static_cast<uint32_t>(val);
}

inline constexpr uint64_t operator""_u64(unsigned long long val) {
  return static_cast<uint64_t>(val);
}

inline constexpr int32_t operator""_i32(unsigned long long val) {
  return static_cast<int32_t>(val);
}

inline constexpr int64_t operator""_i64(unsigned long long val) {
  return static_cast<int64_t>(val);
}