#pragma once

#include <bitset>
#include <cstdint>
#include <libgccjit.h>
#include <utility/utility.hpp>

#ifdef RV64
// RV64
static constexpr auto JIT_REG_TYPE = GCC_JIT_TYPE_UNSIGNED_LONG;
static constexpr auto JIT_SIGNED_TYPE = GCC_JIT_TYPE_LONG;
using reg_t = uint64_t;
using signed_t = int64_t;

#else
// RV32
static constexpr auto JIT_REG_TYPE = GCC_JIT_TYPE_UNSIGNED_INT;
static constexpr auto JIT_SIGNED_TYPE = GCC_JIT_TYPE_INT;
using reg_t = uint32_t;
using signed_t = int32_t;
#endif

inline constexpr reg_t operator""_reg(unsigned long long val) {
  return static_cast<reg_t>(val);
}

// Register names
static constexpr auto zero = 0;
static constexpr auto ra = 1;
static constexpr auto sp = 2;
static constexpr auto gp = 3;
static constexpr auto tp = 4;
static constexpr auto t0 = 5;
static constexpr auto t1 = 6;
static constexpr auto t2 = 7;
static constexpr auto s0 = 8;
static constexpr auto fp = 8;
static constexpr auto s1 = 9;
static constexpr auto a0 = 10;
static constexpr auto a1 = 11;
static constexpr auto a2 = 12;
static constexpr auto a3 = 13;
static constexpr auto a4 = 14;
static constexpr auto a5 = 15;
static constexpr auto a6 = 16;
static constexpr auto a7 = 17;
static constexpr auto s2 = 18;
static constexpr auto s3 = 19;
static constexpr auto s4 = 20;
static constexpr auto s5 = 21;
static constexpr auto s6 = 22;
static constexpr auto s7 = 23;
static constexpr auto s8 = 24;
static constexpr auto s9 = 25;
static constexpr auto s10 = 26;
static constexpr auto s11 = 27;
static constexpr auto t3 = 28;
static constexpr auto t4 = 29;
static constexpr auto t5 = 30;
static constexpr auto t6 = 31;
