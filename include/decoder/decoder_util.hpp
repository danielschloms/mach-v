#pragma once

#include <cstddef>
#include <cstdint>
#include <decoder/decoder.hpp>
#include <utility/utility.hpp>

// --- Common helpers ---

inline constexpr auto extract_bits(size_t const value, unsigned const low_bit,
                                   unsigned const width) -> uint32_t {
  return (value >> low_bit) & ((1 << width) - 1);
}

inline constexpr auto ones_mask(unsigned const low_bit,
                                unsigned const width) -> uint32_t {
  return ((1 << width) - 1) << low_bit;
}

inline constexpr auto extract_opcode(Instruction const instruction) -> uint8_t {
  return instruction & ones_mask(0, 7);
}

// --- Specific field extraction ---

inline constexpr auto extract_imm_I(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 20, 12);
}

inline constexpr auto extract_imm_J(Instruction const instruction) -> uint32_t {
  uint32_t const imm_20 = extract_bits(instruction, 31, 1);
  uint32_t const imm_19_12 = extract_bits(instruction, 12, 8);
  uint32_t const imm_11 = extract_bits(instruction, 20, 1);
  uint32_t const imm_10_1 = extract_bits(instruction, 21, 10);
  return (imm_10_1 << 1) | (imm_11 << 11) | (imm_19_12 << 12) | (imm_20 << 20);
}

inline constexpr auto extract_imm_S(Instruction const instruction) -> uint32_t {
  uint32_t const imm_4_0 = extract_bits(instruction, 7, 5);
  uint32_t const imm_11_5 = extract_bits(instruction, 25, 7);
  return imm_4_0 | (imm_11_5 << 5);
}

inline constexpr auto extract_imm_B(Instruction const instruction) -> uint32_t {
  uint32_t const imm_10_5 = extract_bits(instruction, 25, 6);
  uint32_t const imm_4_1 = extract_bits(instruction, 8, 4);
  uint32_t const imm_11 = extract_bits(instruction, 7, 1);
  uint32_t const imm_12 = extract_bits(instruction, 31, 1);
  return (imm_4_1 << 1) | (imm_10_5 << 5) | (imm_11 << 11) | (imm_12 << 12);
}

inline constexpr auto extract_imm_U(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 12, 20) << 12;
}

inline constexpr auto
extract_funct3(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 12, 3);
}

inline constexpr auto
extract_funct3_compressed(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 13, 3);
}

inline constexpr auto
extract_funct7(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 25, 7);
}

inline constexpr auto extract_rd(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 7, 5);
}

inline constexpr auto extract_rs1(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 15, 5);
}

inline constexpr auto extract_rs2(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 20, 5);
}

// --- Compressed specific ---

// Load/Store
inline constexpr auto
extract_imm_CL(Instruction const instruction) -> uint32_t {
  uint32_t const imm_6 = extract_bits(instruction, 5, 1);
  uint32_t const imm_2 = extract_bits(instruction, 6, 1);
  uint32_t const imm_5_3 = extract_bits(instruction, 10, 3);
  return (imm_2 << 2) | (imm_5_3 << 3) | (imm_6 << 6);
}

inline constexpr auto
extract_imm_CI_LWSP(Instruction const instruction) -> uint32_t {
  uint32_t const imm_7_6 = extract_bits(instruction, 2, 2);
  uint32_t const imm_4_2 = extract_bits(instruction, 4, 3);
  uint32_t const imm_5 = extract_bits(instruction, 12, 1);
  return (imm_7_6 << 6) | (imm_4_2 << 2) | (imm_5 << 5);
}

inline constexpr auto
extract_imm_CSS_SWSP(Instruction const instruction) -> uint32_t {
  uint32_t const imm_7_6 = extract_bits(instruction, 7, 2);
  uint32_t const imm_5_2 = extract_bits(instruction, 9, 4);
  return (imm_7_6 << 6) | (imm_5_2 << 2);
}

inline constexpr auto
extract_imm_CS(Instruction const instruction) -> uint32_t {
  uint32_t const imm_6 = extract_bits(instruction, 5, 1);
  uint32_t const imm_2 = extract_bits(instruction, 6, 1);
  uint32_t const imm_5_3 = extract_bits(instruction, 10, 3);

  return (imm_6 << 6) | (imm_2 << 2) | (imm_5_3 << 3);
}

inline constexpr auto
extract_imm_CIW(Instruction const instruction) -> uint32_t {
  uint32_t const imm_3 = extract_bits(instruction, 5, 1);
  uint32_t const imm_2 = extract_bits(instruction, 6, 1);
  uint32_t const imm_9_6 = extract_bits(instruction, 7, 4);
  uint32_t const imm_5_4 = extract_bits(instruction, 11, 2);
  return (imm_2 << 2) | (imm_3 << 3) | (imm_5_4 << 4) | (imm_9_6 << 6);
}

inline constexpr auto
extract_imm_CJ(Instruction const instruction) -> uint32_t {
  uint32_t const imm_5 = extract_bits(instruction, 2, 1);
  uint32_t const imm_3_1 = extract_bits(instruction, 3, 3);
  uint32_t const imm_7 = extract_bits(instruction, 6, 1);
  uint32_t const imm_6 = extract_bits(instruction, 7, 1);
  uint32_t const imm_10 = extract_bits(instruction, 8, 1);
  uint32_t const imm_9_8 = extract_bits(instruction, 9, 2);
  uint32_t const imm_4 = extract_bits(instruction, 11, 1);
  uint32_t const imm_11 = extract_bits(instruction, 12, 1);
  return (imm_3_1 << 1) | (imm_4 << 4) | (imm_5 << 5) | (imm_6 << 6) |
         (imm_7 << 7) | (imm_9_8 << 8) | (imm_10 << 10) | (imm_11 << 11);
}

inline constexpr auto
extract_imm_CI_CB_arith(Instruction const instruction) -> uint32_t {
  uint32_t const imm_4_0 = extract_bits(instruction, 2, 5);
  uint32_t const imm_5 = extract_bits(instruction, 12, 1);
  return imm_4_0 | (imm_5 << 5);
}

inline constexpr auto
extract_imm_CB_branch(Instruction const instruction) -> uint32_t {
  uint32_t const imm_5 = extract_bits(instruction, 2, 1);
  uint32_t const imm_2_1 = extract_bits(instruction, 3, 2);
  uint32_t const imm_7_6 = extract_bits(instruction, 5, 2);
  uint32_t const imm_4_3 = extract_bits(instruction, 10, 2);
  uint32_t const imm_8 = extract_bits(instruction, 12, 1);
  return (imm_5 << 5) | (imm_2_1 << 1) | (imm_7_6 << 6) | (imm_4_3 << 3) |
         (imm_8 << 8);
}

inline constexpr auto
extract_imm_CI_ADDI16SP(Instruction const instruction) -> uint32_t {
  uint32_t const imm_5 = extract_bits(instruction, 2, 1);
  uint32_t const imm_8_7 = extract_bits(instruction, 3, 2);
  uint32_t const imm_6 = extract_bits(instruction, 5, 1);
  uint32_t const imm_4 = extract_bits(instruction, 6, 1);
  uint32_t const imm_9 = extract_bits(instruction, 12, 1);
  return (imm_4 << 4) | (imm_5 << 5) | (imm_6 << 6) | (imm_8_7 << 7) |
         (imm_9 << 9);
}

inline constexpr auto
extract_imm_CI_LUI(Instruction const instruction) -> uint32_t {
  uint32_t const imm_16_12 = extract_bits(instruction, 2, 5);
  uint32_t const imm_17 = extract_bits(instruction, 12, 1);
  return (imm_16_12 << 12) | (imm_17 << 17);
}

inline constexpr auto
extract_rd_rs1_p(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 7, 3) + 8;
}

inline constexpr auto
extract_rd_rs2_p(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 2, 3) + 8;
}

inline constexpr auto
extract_rs2_compressed(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 2, 5);
}

inline constexpr auto
extract_funct2_CB_arith(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 10, 2);
}

inline constexpr auto
extract_funct2_CS_arith(Instruction const instruction) -> uint32_t {
  return extract_bits(instruction, 5, 2);
}