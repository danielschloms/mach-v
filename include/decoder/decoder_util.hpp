#pragma once

#include "decoder/decoder.hpp"
#include <cstdint>

inline constexpr auto extract_bits(uint32_t const value, unsigned const low_bit,
                                   unsigned const width) -> uint32_t {
  return (value >> low_bit) & ((1 << width) - 1);
}

inline constexpr auto ones_mask(unsigned const low_bit, unsigned const width)
    -> uint32_t {
  return ((1 << width) - 1) << low_bit;
}

inline constexpr auto extract_opcode(Instruction instruction) -> uint32_t {
  return instruction & ones_mask(0, 7);
}

inline constexpr auto extract_imm_J(Instruction instruction) -> uint32_t {
  uint32_t const imm_20 = extract_bits(instruction, 31, 1);
  uint32_t const imm_19_12 = extract_bits(instruction, 12, 8);
  uint32_t const imm_11 = extract_bits(instruction, 20, 1);
  uint32_t const imm_10_1 = extract_bits(instruction, 21, 10);
  return (imm_10_1 << 1) | (imm_11 << 11) | (imm_19_12 << 12) | (imm_20 << 20);
}

inline constexpr auto extract_imm_S(Instruction instruction) -> uint32_t {
  uint32_t const imm_4_0 = extract_bits(instruction, 7, 5);
  uint32_t const imm_11_5 = extract_bits(instruction, 25, 7);
  return imm_4_0 | (imm_11_5 << 5);
}

inline constexpr auto extract_funct3(Instruction instruction) -> uint32_t {
  return extract_bits(instruction, 12, 3);
}

inline constexpr auto extract_rd(Instruction instruction) -> uint32_t {
  return extract_bits(instruction, 7, 5);
}

inline constexpr auto extract_rs1(Instruction instruction) -> uint32_t {
  return extract_bits(instruction, 15, 5);
}

inline constexpr auto extract_rs2(Instruction instruction) -> uint32_t {
  return extract_bits(instruction, 20, 5);
}