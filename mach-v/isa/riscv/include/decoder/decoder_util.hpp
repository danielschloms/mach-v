/**
 * @file
 * @author Daniel Schloms
 * @brief Extraction of opcodes, register indices and immediates from
 * instruction words.
 *
 * Fields are named as in riscv-opcodes. Immediates are not sign extended and
 * keep their bit positions in the immediate, so `*hi | *lo` == `*hilo`.
 */

#pragma once

#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <decoder/decoder.hpp>
#include <utility/utility.hpp>

/// `width` bits of `value` from `low_bit` on, shifted down to bit 0
constexpr auto extract_bits(size_t const value, unsigned const low_bit,
                            unsigned const width) -> reg_t {
  return (value >> low_bit) & ((1U << width) - 1);
}

/// A mask of `width` ones from `low_bit` on
constexpr auto ones_mask(unsigned const low_bit, unsigned const width)
    -> reg_t {
  return ((1U << width) - 1) << low_bit;
}

/// The 7-bit major opcode
constexpr auto extract_opcode(Instruction const instruction) -> uint8_t {
  return instruction & ones_mask(0, 7);
}

// --- Base and scalar extension fields ---

/// `rd`: bits [11:7]
constexpr auto extract_rd(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

/// `rs1`: bits [19:15]
constexpr auto extract_rs1(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 15, 5);
}

/// `rs2`: bits [24:20]
constexpr auto extract_rs2(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 5);
}

/// `rs3`: bits [31:27]
constexpr auto extract_rs3(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 27, 5);
}

/// `imm12`: bits [31:20]
constexpr auto extract_imm12(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 12);
}

/// `imm20`: bits [31:12], shifted left by 12
constexpr auto extract_imm20(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 12, 20) << 12;
}

/// `jimm20`: reassembled from its bit fields
constexpr auto extract_jimm20(Instruction const instruction) -> reg_t {
  reg_t const imm_20 = extract_bits(instruction, 31, 1);
  reg_t const imm_19_12 = extract_bits(instruction, 12, 8);
  reg_t const imm_11 = extract_bits(instruction, 20, 1);
  reg_t const imm_10_1 = extract_bits(instruction, 21, 10);
  return (imm_10_1 << 1) | (imm_11 << 11) | (imm_19_12 << 12) | (imm_20 << 20);
}

/// Shift amount of RV32 shifts and of the RV64 *w shifts
constexpr auto extract_shamtw(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 5);
}

/// Shift amount of RV64 shifts
constexpr auto extract_shamtd(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 6);
}

/// `fm`: bits [31:28]
constexpr auto extract_fm(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 28, 4);
}

/// `pred`: bits [27:24]
constexpr auto extract_pred(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 24, 4);
}

/// `succ`: bits [23:20]
constexpr auto extract_succ(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 4);
}

/// Acquire bit (A extension)
constexpr auto extract_aq(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 26, 1);
}

/// Release bit (A extension)
constexpr auto extract_rl(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 25, 1);
}

/// `csr`: bits [31:20]
constexpr auto extract_csr(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 12);
}

/// `zimm5`: bits [19:15]
constexpr auto extract_zimm5(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 15, 5);
}

/// `imm12hi`: bits [31:25], shifted left by 5
constexpr auto extract_imm12hi(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 25, 7) << 5;
}

/// `imm12lo`: bits [11:7]
constexpr auto extract_imm12lo(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

/// `imm12hilo`: imm12hi | imm12lo
constexpr auto extract_imm12hilo(Instruction const instruction) -> reg_t {
  return extract_imm12hi(instruction) | extract_imm12lo(instruction);
}

/// `bimm12hi`: reassembled from its bit fields
constexpr auto extract_bimm12hi(Instruction const instruction) -> reg_t {
  reg_t const imm_12 = extract_bits(instruction, 31, 1);
  reg_t const imm_10_5 = extract_bits(instruction, 25, 6);
  return (imm_10_5 << 5) | (imm_12 << 12);
}

/// `bimm12lo`: reassembled from its bit fields
constexpr auto extract_bimm12lo(Instruction const instruction) -> reg_t {
  reg_t const imm_11 = extract_bits(instruction, 7, 1);
  reg_t const imm_4_1 = extract_bits(instruction, 8, 4);
  return (imm_4_1 << 1) | (imm_11 << 11);
}

/// `bimm12hilo`: bimm12hi | bimm12lo
constexpr auto extract_bimm12hilo(Instruction const instruction) -> reg_t {
  return extract_bimm12hi(instruction) | extract_bimm12lo(instruction);
}

/// `rm`: bits [14:12]
constexpr auto extract_rm(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 12, 3);
}

/// Whether @a rm is neither a rounding mode nor dynamic
constexpr auto is_reserved_rm(reg_t const rm) -> bool {
  return rm > rm_rmm && rm != rm_dyn;
}

// --- Vector fields ---

/// `vd`: bits [11:7]
constexpr auto extract_vd(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

/// `vs3`: bits [11:7]
constexpr auto extract_vs3(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

/// `vs1`: bits [19:15]
constexpr auto extract_vs1(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 15, 5);
}

/// `vs2`: bits [24:20]
constexpr auto extract_vs2(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 5);
}

/// `vm`: bits [25]
constexpr auto extract_vm(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 25, 1);
}

/// Not sign extended, as the extension depends on the instruction
constexpr auto extract_simm5(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 15, 5);
}

/// vtype immediate of vsetivli
constexpr auto extract_zimm10(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 10);
}

/// vtype immediate of vsetvli
constexpr auto extract_zimm11(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 20, 11);
}

// --- Compressed register fields ---

/// `rd_n0`: bits [11:7]
constexpr auto extract_rd_n0(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

/// `rd_n2`: bits [11:7]
constexpr auto extract_rd_n2(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

/// `c_rs2`: bits [6:2]
constexpr auto extract_c_rs2(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5);
}

/// `c_rs2_n0`: bits [6:2]
constexpr auto extract_c_rs2_n0(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5);
}

/// `c_rs1_n0`: bits [11:7]
constexpr auto extract_c_rs1_n0(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

/// `rs1_n0`: bits [11:7]
constexpr auto extract_rs1_n0(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

/// `rd_rs1_p`: bits [9:7], + 8 (x8-x15)
constexpr auto extract_rd_rs1_p(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 3) + 8;
}

/// `rs1_p`: bits [9:7], + 8 (x8-x15)
constexpr auto extract_rs1_p(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 3) + 8;
}

/// `rd_rs1_n0`: bits [11:7]
constexpr auto extract_rd_rs1_n0(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 7, 5);
}

/// `rs2_p`: bits [4:2], + 8 (x8-x15)
constexpr auto extract_rs2_p(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 3) + 8;
}

/// `rd_p`: bits [4:2], + 8 (x8-x15)
constexpr auto extract_rd_p(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 3) + 8;
}

// --- Compressed immediates ---

/// `c_uimm8sphi`: reassembled from its bit fields
constexpr auto extract_c_uimm8sphi(Instruction const instruction) -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 12, 1);
  return imm_5 << 5;
}

/// `c_uimm8splo`: reassembled from its bit fields
constexpr auto extract_c_uimm8splo(Instruction const instruction) -> reg_t {
  reg_t const imm_7_6 = extract_bits(instruction, 2, 2);
  reg_t const imm_4_2 = extract_bits(instruction, 4, 3);
  return (imm_7_6 << 6) | (imm_4_2 << 2);
}

/// `c_uimm8sphilo`: c_uimm8sphi | c_uimm8splo
constexpr auto extract_c_uimm8sphilo(Instruction const instruction) -> reg_t {
  return extract_c_uimm8sphi(instruction) | extract_c_uimm8splo(instruction);
}

/// `c_uimm8sp_s`: reassembled from its bit fields
constexpr auto extract_c_uimm8sp_s(Instruction const instruction) -> reg_t {
  reg_t const imm_7_6 = extract_bits(instruction, 7, 2);
  reg_t const imm_5_2 = extract_bits(instruction, 9, 4);
  return (imm_7_6 << 6) | (imm_5_2 << 2);
}

/// `c_bimm9hi`: reassembled from its bit fields
constexpr auto extract_c_bimm9hi(Instruction const instruction) -> reg_t {
  reg_t const imm_4_3 = extract_bits(instruction, 10, 2);
  reg_t const imm_8 = extract_bits(instruction, 12, 1);
  return (imm_4_3 << 3) | (imm_8 << 8);
}

/// `c_bimm9lo`: reassembled from its bit fields
constexpr auto extract_c_bimm9lo(Instruction const instruction) -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 2, 1);
  reg_t const imm_2_1 = extract_bits(instruction, 3, 2);
  reg_t const imm_7_6 = extract_bits(instruction, 5, 2);
  return (imm_5 << 5) | (imm_2_1 << 1) | (imm_7_6 << 6);
}

/// `c_bimm9hilo`: c_bimm9hi | c_bimm9lo
constexpr auto extract_c_bimm9hilo(Instruction const instruction) -> reg_t {
  return extract_c_bimm9hi(instruction) | extract_c_bimm9lo(instruction);
}

/// `c_imm12`: reassembled from its bit fields
constexpr auto extract_c_imm12(Instruction const instruction) -> reg_t {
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

/// `c_imm6hi`: reassembled from its bit fields
constexpr auto extract_c_imm6hi(Instruction const instruction) -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 12, 1);
  return imm_5 << 5;
}

/// `c_imm6lo`: bits [6:2]
constexpr auto extract_c_imm6lo(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5);
}

/// `c_imm6hilo`: c_imm6hi | c_imm6lo
constexpr auto extract_c_imm6hilo(Instruction const instruction) -> reg_t {
  return extract_c_imm6hi(instruction) | extract_c_imm6lo(instruction);
}

/// `c_nzuimm5`: bits [6:2]
constexpr auto extract_c_nzuimm5(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5);
}

/// `c_nzuimm10`: reassembled from its bit fields
constexpr auto extract_c_nzuimm10(Instruction const instruction) -> reg_t {
  reg_t const imm_3 = extract_bits(instruction, 5, 1);
  reg_t const imm_2 = extract_bits(instruction, 6, 1);
  reg_t const imm_9_6 = extract_bits(instruction, 7, 4);
  reg_t const imm_5_4 = extract_bits(instruction, 11, 2);
  return (imm_2 << 2) | (imm_3 << 3) | (imm_5_4 << 4) | (imm_9_6 << 6);
}

/// `c_uimm7hi`: reassembled from its bit fields
constexpr auto extract_c_uimm7hi(Instruction const instruction) -> reg_t {
  reg_t const imm_5_3 = extract_bits(instruction, 10, 3);
  return imm_5_3 << 3;
}

/// `c_uimm7lo`: reassembled from its bit fields
constexpr auto extract_c_uimm7lo(Instruction const instruction) -> reg_t {
  reg_t const imm_6 = extract_bits(instruction, 5, 1);
  reg_t const imm_2 = extract_bits(instruction, 6, 1);
  return (imm_2 << 2) | (imm_6 << 6);
}

/// `c_uimm7hilo`: c_uimm7hi | c_uimm7lo
constexpr auto extract_c_uimm7hilo(Instruction const instruction) -> reg_t {
  return extract_c_uimm7hi(instruction) | extract_c_uimm7lo(instruction);
}

/// Doubleword offsets of c.fld/c.fsd (CL), c.fldsp (CI) and c.fsdsp (CSS)
constexpr auto extract_c_uimm8hi(Instruction const instruction) -> reg_t {
  reg_t const imm_5_3 = extract_bits(instruction, 10, 3);
  return imm_5_3 << 3;
}

/// `c_uimm8lo`: reassembled from its bit fields
constexpr auto extract_c_uimm8lo(Instruction const instruction) -> reg_t {
  reg_t const imm_7_6 = extract_bits(instruction, 5, 2);
  return imm_7_6 << 6;
}

/// `c_uimm8hilo`: c_uimm8hi | c_uimm8lo
constexpr auto extract_c_uimm8hilo(Instruction const instruction) -> reg_t {
  return extract_c_uimm8hi(instruction) | extract_c_uimm8lo(instruction);
}

/// `c_uimm9sphi`: reassembled from its bit fields
constexpr auto extract_c_uimm9sphi(Instruction const instruction) -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 12, 1);
  return imm_5 << 5;
}

/// `c_uimm9splo`: reassembled from its bit fields
constexpr auto extract_c_uimm9splo(Instruction const instruction) -> reg_t {
  reg_t const imm_4_3 = extract_bits(instruction, 5, 2);
  reg_t const imm_8_6 = extract_bits(instruction, 2, 3);
  return (imm_4_3 << 3) | (imm_8_6 << 6);
}

/// `c_uimm9sphilo`: c_uimm9sphi | c_uimm9splo
constexpr auto extract_c_uimm9sphilo(Instruction const instruction) -> reg_t {
  return extract_c_uimm9sphi(instruction) | extract_c_uimm9splo(instruction);
}

/// `c_uimm9sp_s`: reassembled from its bit fields
constexpr auto extract_c_uimm9sp_s(Instruction const instruction) -> reg_t {
  reg_t const imm_5_3 = extract_bits(instruction, 10, 3);
  reg_t const imm_8_6 = extract_bits(instruction, 7, 3);
  return (imm_5_3 << 3) | (imm_8_6 << 6);
}

/// `c_nzimm6hi`: bits [12], shifted left by 5
constexpr auto extract_c_nzimm6hi(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 12, 1) << 5;
}

/// `c_nzimm6lo`: bits [6:2]
constexpr auto extract_c_nzimm6lo(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5);
}

/// `c_nzimm6hilo`: c_nzimm6hi | c_nzimm6lo
constexpr auto extract_c_nzimm6hilo(Instruction const instruction) -> reg_t {
  return extract_c_nzimm6hi(instruction) | extract_c_nzimm6lo(instruction);
}

/// `c_nzimm10hi`: bits [12], shifted left by 9
constexpr auto extract_c_nzimm10hi(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 12, 1) << 9;
}

/// `c_nzimm10lo`: reassembled from its bit fields
constexpr auto extract_c_nzimm10lo(Instruction const instruction) -> reg_t {
  reg_t const imm_5 = extract_bits(instruction, 2, 1);
  reg_t const imm_8_7 = extract_bits(instruction, 3, 2);
  reg_t const imm_6 = extract_bits(instruction, 5, 1);
  reg_t const imm_4 = extract_bits(instruction, 6, 1);
  return (imm_4 << 4) | (imm_5 << 5) | (imm_6 << 6) | (imm_8_7 << 7);
}

/// `c_nzimm10hilo`: c_nzimm10hi | c_nzimm10lo
constexpr auto extract_c_nzimm10hilo(Instruction const instruction) -> reg_t {
  return extract_c_nzimm10hi(instruction) | extract_c_nzimm10lo(instruction);
}

/// `c_nzimm18hi`: bits [12], shifted left by 17
constexpr auto extract_c_nzimm18hi(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 12, 1) << 17;
}

/// `c_nzimm18lo`: bits [6:2], shifted left by 12
constexpr auto extract_c_nzimm18lo(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5) << 12;
}

/// `c_nzimm18hilo`: c_nzimm18hi | c_nzimm18lo
constexpr auto extract_c_nzimm18hilo(Instruction const instruction) -> reg_t {
  return extract_c_nzimm18hi(instruction) | extract_c_nzimm18lo(instruction);
}

/// shamt[5] of c.slli, c.srli, c.srai (RV64; reserved on RV32)
constexpr auto extract_c_nzuimm6hi(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 12, 1) << 5;
}

/// `c_nzuimm6lo`: bits [6:2]
constexpr auto extract_c_nzuimm6lo(Instruction const instruction) -> reg_t {
  return extract_bits(instruction, 2, 5);
}

/// `c_nzuimm6hilo`: c_nzuimm6hi | c_nzuimm6lo
constexpr auto extract_c_nzuimm6hilo(Instruction const instruction) -> reg_t {
  return extract_c_nzuimm6hi(instruction) | extract_c_nzuimm6lo(instruction);
}
