#pragma once

#include <cstdint>

#include <libgccjit.h>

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