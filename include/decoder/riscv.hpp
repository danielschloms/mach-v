#pragma once

#include <array>
#include <cstdint>
#include <libgccjit.h>
#include <utility/utility.hpp>

#ifdef RV64
// RV64
static constexpr auto JIT_REG_TYPE = GCC_JIT_TYPE_UINT64_T;
static constexpr auto JIT_SIGNED_REG_TYPE = GCC_JIT_TYPE_INT64_T;
static constexpr auto JIT_UWIDE_TYPE = GCC_JIT_TYPE_UINT128_T;
using reg_t = uint64_t;
using signed_reg_t = int64_t;

#else
// RV32
static constexpr auto JIT_REG_TYPE = GCC_JIT_TYPE_UINT32_T;
static constexpr auto JIT_SIGNED_REG_TYPE = GCC_JIT_TYPE_INT32_T;
static constexpr auto JIT_UWIDE_TYPE = GCC_JIT_TYPE_UINT64_T;
using reg_t = uint32_t;
using signed_reg_t = int32_t;
#endif

inline constexpr reg_t operator""_reg(unsigned long long val) {
  return static_cast<reg_t>(val);
}

// Immediate widths
static constexpr auto imm_width_I = 12;
static constexpr auto imm_width_S = 12;
static constexpr auto imm_width_B = 13;
static constexpr auto imm_width_U = 32;
static constexpr auto imm_width_J = 21;
static constexpr auto imm_width_CIW = 10;

// Load/Store
static constexpr auto imm_width_CL = 7;
static constexpr auto imm_width_CI_LWSP = 8;
static constexpr auto imm_width_CS = 7;
static constexpr auto imm_width_CSS_SWSP = 8;

static constexpr auto imm_width_CJ = 12;
static constexpr auto imm_width_CI_CB_arith = 6;
static constexpr auto imm_width_CI_ADDI16SP = 10;
static constexpr auto imm_width_CI_LUI = 18;
static constexpr auto imm_width_CB_branch = 9;

// Data width
static constexpr auto width_byte = 8;
static constexpr auto width_hword = 16;
static constexpr auto width_word = 32;
static constexpr auto width_dword = 64;
static constexpr auto width_qword = 128;

static constexpr auto bytes_hword = 2;
static constexpr auto bytes_word = 4;
static constexpr auto bytes_dword = 8;
static constexpr auto bytes_qword = 16;

// Opcodes
static constexpr auto LOAD = 0b0000011;
static constexpr auto STORE = 0b0100011;
static constexpr auto MADD = 0b1000011;
static constexpr auto BRANCH = 0b1100011;

static constexpr auto LOAD_FP = 0b0000111;
static constexpr auto STORE_FP = 0b0100111;
static constexpr auto MSUB = 0b1000111;
static constexpr auto JALR = 0b1100111;

static constexpr auto CUSTOM_0 = 0b0001011;
static constexpr auto CUSTOM_1 = 0b0101011;
static constexpr auto NMSUB = 0b1001011;

static constexpr auto MISC_MEM = 0b0001111;
static constexpr auto AMO = 0b0101111;
static constexpr auto NMADD = 0b1001111;
static constexpr auto JAL = 0b1101111;

static constexpr auto OP_IMM = 0b0010011;
static constexpr auto OP = 0b0110011;
static constexpr auto OP_FP = 0b1010011;
static constexpr auto SYSTEM = 0b1110011;

static constexpr auto AUIPC = 0b0010111;
static constexpr auto LUI = 0b0110111;

static constexpr auto OP_IMM_32 = 0b0011011;
static constexpr auto OP_32 = 0b0111011;
static constexpr auto CUSTOM_2_OR_RV128 = 0b1011011;
static constexpr auto CUSTOM_3_OR_RV128 = 0b1111011;

// ABI names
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

// ABI names table
static constexpr auto abi_name_table = std::to_array(
    {"zero", "ra", "sp", "gp", "tp",  "t0",  "t1", "t2", "s0/fp", "s1", "a0",
     "a1",   "a2", "a3", "a4", "a5",  "a6",  "a7", "s2", "s3",    "s4", "s5",
     "s6",   "s7", "s8", "s9", "s10", "s11", "t3", "t4", "t5",    "t6"});
