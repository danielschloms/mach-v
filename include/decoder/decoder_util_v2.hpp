#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <decoder/decoder.hpp>
#include <utility/utility.hpp>

// --- Common helpers ---

inline constexpr auto extract_bits(size_t const value, unsigned const low_bit,
                                   unsigned const width) -> reg_t {
  return (value >> low_bit) & ((1 << width) - 1);
}

inline constexpr auto ones_mask(unsigned const low_bit, unsigned const width)
    -> reg_t {
  return ((1 << width) - 1) << low_bit;
}

inline constexpr auto extract_opcode(Instruction const instruction) -> uint8_t {
  return instruction & ones_mask(0, 7);
}

// --- Specific field extraction ---

inline constexpr auto extract_rd(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

inline constexpr auto extract_rs1(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 15, 5);
}

inline constexpr auto extract_rs2(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 5);
}

inline constexpr auto extract_rs3(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 27, 5);
}

inline constexpr auto extract_imm12(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 12);
}

inline constexpr auto extract_imm20(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 12, 20) << 12;
}

inline constexpr auto extract_jimm20(Instruction const instruction) -> reg_t {
  reg_t const imm_20 = extract_bits(instruction, 31, 1);
  reg_t const imm_19_12 = extract_bits(instruction, 12, 8);
  reg_t const imm_11 = extract_bits(instruction, 20, 1);
  reg_t const imm_10_1 = extract_bits(instruction, 21, 10);
  return (imm_10_1 << 1) | (imm_11 << 11) | (imm_19_12 << 12) | (imm_20 << 20);
}

inline constexpr auto extract_shamtw(Instruction const instruction) -> reg_t {
#ifdef RV64
  // Width is 6 instead of 5 bits on RV64
  return extract_bits(instruction, 20, 6);
#else
  return extract_bits(instruction, 20, 5);
#endif
}

inline constexpr auto extract_fm(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 28, 4);
}

inline constexpr auto extract_pred(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 24, 4);
}

inline constexpr auto extract_succ(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 4);
}

inline constexpr auto extract_csr(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 12);
}

inline constexpr auto extract_zimm5(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 15, 5);
}

inline constexpr auto extract_imm12hi(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 25, 7) << 5;
}

inline constexpr auto extract_imm12lo(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

inline constexpr auto extract_imm12hilo(Instruction const instruction)
    -> reg_t {
  return extract_imm12hi(instruction) | extract_imm12lo(instruction);
}

inline constexpr auto extract_bimm12hi(Instruction const instruction) -> reg_t {
  reg_t const imm_12 = extract_bits(instruction, 31, 1);
  reg_t const imm_10_5 = extract_bits(instruction, 25, 6);
  return (imm_10_5 << 5) | (imm_12 << 12);
}

inline constexpr auto extract_bimm12lo(Instruction const instruction) -> reg_t {
  reg_t const imm_11 = extract_bits(instruction, 7, 1);
  reg_t const imm_4_1 = extract_bits(instruction, 8, 4);
  return (imm_4_1 << 1) | (imm_11 << 11);
}

inline constexpr auto extract_bimm12hilo(Instruction const instruction)
    -> reg_t {
  return extract_bimm12hi(instruction) | extract_bimm12lo(instruction);
}

inline constexpr auto extract_rm(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 12, 3);
}

// --- Compressed specific ---

// Register fields

inline constexpr auto extract_rd_n0(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

inline constexpr auto extract_rd_n2(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

inline constexpr auto extract_c_rs2(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5);
}

inline constexpr auto extract_c_rs2_n0(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5);
}

inline constexpr auto extract_c_rs1_n0(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

inline constexpr auto extract_rs1_n0(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

inline constexpr auto extract_rd_rs1_p(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 3) + 8;
}

inline constexpr auto extract_rs1_p(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 3) + 8;
}

inline constexpr auto extract_rd_rs1_n0(Instruction const instruction)
    -> reg_t {
  return extract_bits(instruction, 7, 5);
}

inline constexpr auto extract_rs2_p(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 3) + 8;
}

inline constexpr auto extract_rd_p(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 3) + 8;
}

// Immediates

inline constexpr auto extract_c_uimm8sphi(Instruction const instruction)
    -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 12, 1);
  return imm_5 << 5;
}

inline constexpr auto extract_c_uimm8splo(Instruction const instruction)
    -> reg_t {
  reg_t const imm_7_6 = extract_bits(instruction, 2, 2);
  reg_t const imm_4_2 = extract_bits(instruction, 4, 3);
  return (imm_7_6 << 6) | (imm_4_2 << 2);
}

inline constexpr auto extract_c_uimm8sphilo(Instruction const instruction)
    -> reg_t {
  return extract_c_uimm8sphi(instruction) | extract_c_uimm8splo(instruction);
}

inline constexpr auto extract_c_uimm8sp_s(Instruction const instruction)
    -> reg_t {
  reg_t const imm_7_6 = extract_bits(instruction, 7, 2);
  reg_t const imm_5_2 = extract_bits(instruction, 9, 4);
  return (imm_7_6 << 6) | (imm_5_2 << 2);
}

inline constexpr auto extract_c_bimm9hi(Instruction const instruction)
    -> reg_t {
  reg_t const imm_4_3 = extract_bits(instruction, 10, 2);
  reg_t const imm_8 = extract_bits(instruction, 12, 1);
  return (imm_4_3 << 3) | (imm_8 << 8);
}

inline constexpr auto extract_c_bimm9lo(Instruction const instruction)
    -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 2, 1);
  reg_t const imm_2_1 = extract_bits(instruction, 3, 2);
  reg_t const imm_7_6 = extract_bits(instruction, 5, 2);
  return (imm_5 << 5) | (imm_2_1 << 1) | (imm_7_6 << 6);
}

inline constexpr auto extract_c_bimm9hilo(Instruction const instruction)
    -> reg_t {
  return extract_c_bimm9hi(instruction) | extract_c_bimm9lo(instruction);
}

inline constexpr auto extract_c_imm12(Instruction const instruction) -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 2, 1);
  reg_t const imm_3_1 = extract_bits(instruction, 3, 3);
  reg_t const imm_7 = extract_bits(instruction, 6, 1);
  reg_t const imm_6 = extract_bits(instruction, 7, 1);
  reg_t const imm_10 = extract_bits(instruction, 8, 1);
  reg_t const imm_9_8 = extract_bits(instruction, 9, 2);
  reg_t const imm_4 = extract_bits(instruction, 11, 1);
  reg_t const imm_11 = extract_bits(instruction, 12, 1);
  return (imm_3_1 << 1) | (imm_4 << 4) | (imm_5 << 5) | (imm_6 << 6) |
         (imm_7 << 7) | (imm_9_8 << 8) | (imm_10 << 10) | (imm_11 << 11);
}

inline constexpr auto extract_c_imm6hi(Instruction const instruction) -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 12, 1);
  return imm_5 << 5;
}

inline constexpr auto extract_c_imm6lo(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5);
}

inline constexpr auto extract_c_imm6hilo(Instruction const instruction)
    -> reg_t {
  return extract_c_imm6hi(instruction) | extract_c_imm6lo(instruction);
}

inline constexpr auto extract_c_nzuimm5(Instruction const instruction)
    -> reg_t {
  return extract_bits(instruction, 2, 5);
}

inline constexpr auto extract_c_nzuimm10(Instruction const instruction)
    -> reg_t {
  reg_t const imm_3 = extract_bits(instruction, 5, 1);
  reg_t const imm_2 = extract_bits(instruction, 6, 1);
  reg_t const imm_9_6 = extract_bits(instruction, 7, 4);
  reg_t const imm_5_4 = extract_bits(instruction, 11, 2);
  return (imm_2 << 2) | (imm_3 << 3) | (imm_5_4 << 4) | (imm_9_6 << 6);
}

inline constexpr auto extract_c_uimm7hi(Instruction const instruction)
    -> reg_t {
  reg_t const imm_5_3 = extract_bits(instruction, 10, 3);
  return imm_5_3 << 3;
}

inline constexpr auto extract_c_uimm7lo(Instruction const instruction)
    -> reg_t {
  reg_t const imm_6 = extract_bits(instruction, 5, 1);
  reg_t const imm_2 = extract_bits(instruction, 6, 1);
  return (imm_2 << 2) | (imm_6 << 6);
}

inline constexpr auto extract_c_uimm7hilo(Instruction const instruction)
    -> reg_t {
  return extract_c_uimm7hi(instruction) | extract_c_uimm7lo(instruction);
}

inline constexpr auto extract_c_nzimm6hi(Instruction const instruction)
    -> reg_t {
  return extract_bits(instruction, 12, 1) << 5;
}

inline constexpr auto extract_c_nzimm6lo(Instruction const instruction)
    -> reg_t {
  return extract_bits(instruction, 2, 5);
}

inline constexpr auto extract_c_nzimm6hilo(Instruction const instruction)
    -> reg_t {
  return extract_c_nzimm6hi(instruction) | extract_c_nzimm6lo(instruction);
}

inline constexpr auto extract_c_nzimm10hi(Instruction const instruction)
    -> reg_t {
  return extract_bits(instruction, 12, 1) << 9;
}

inline constexpr auto extract_c_nzimm10lo(Instruction const instruction)
    -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 2, 1);
  reg_t const imm_8_7 = extract_bits(instruction, 3, 2);
  reg_t const imm_6 = extract_bits(instruction, 5, 1);
  reg_t const imm_4 = extract_bits(instruction, 6, 1);
  return (imm_4 << 4) | (imm_5 << 5) | (imm_6 << 6) | (imm_8_7 << 7);
}

inline constexpr auto extract_c_nzimm10hilo(Instruction const instruction)
    -> reg_t {
  return extract_c_nzimm10hi(instruction) | extract_c_nzimm10lo(instruction);
}

inline constexpr auto extract_c_nzimm18hi(Instruction const instruction)
    -> reg_t {
  return extract_bits(instruction, 12, 1) << 17;
}

inline constexpr auto extract_c_nzimm18lo(Instruction const instruction)
    -> reg_t {
  return extract_bits(instruction, 2, 5) << 12;
}

inline constexpr auto extract_c_nzimm18hilo(Instruction const instruction)
    -> reg_t {
  return extract_c_nzimm18hi(instruction) | extract_c_nzimm18lo(instruction);
}

inline constexpr auto extract_c_nzuimm6hi(Instruction const instruction)
    -> reg_t {
  return extract_bits(instruction, 12, 1);
}

inline constexpr auto extract_c_nzuimm6lo(Instruction const instruction)
    -> reg_t {
  return extract_bits(instruction, 2, 5);
}

inline constexpr auto extract_c_nzuimm6hilo(Instruction const instruction)
    -> reg_t {
  return extract_c_nzuimm6hi(instruction) | extract_c_nzuimm6lo(instruction);
}