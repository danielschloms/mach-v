/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V I base instruction set and M
 * extension.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/decoder.hpp>
#include <decoder/decoder_compressed.hpp>
#include <decoder/decoder_util.hpp>
#include <jit/jit.hpp>
#include <jit/jit_im.hpp>
#include <jit/jit_zicsr.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <semihosting/semihosting.hpp>
#include <utility/utility.hpp>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// --- Private globals ---

// --- Private function declarations ---

// --- Public function definitions ---

auto insn_div(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  auto const dividend = static_cast<signed_reg_t>(cpu.read_reg(rs1));
  auto const divisor = static_cast<signed_reg_t>(cpu.read_reg(rs2));
  [[unlikely]] if (divisor == 0) {
    cpu.write_reg(rd, static_cast<reg_t>(-1));
  } else {
    cpu.write_reg(rd, dividend / divisor);
  }
#ifndef INTERPRETED
  if (rd != zero) {
    jit_div_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_DIVIDE, true);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_divu(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  auto const dividend = cpu.read_reg(rs1);
  auto const divisor = cpu.read_reg(rs2);
  [[unlikely]] if (divisor == 0) {
    cpu.write_reg(rd, static_cast<reg_t>(-1));
  } else {
    cpu.write_reg(rd, dividend / divisor);
  }
#ifndef INTERPRETED
  if (rd != zero) {
    jit_div_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_DIVIDE, false);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_rem(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  auto const dividend = static_cast<signed_reg_t>(cpu.read_reg(rs1));
  auto const divisor = static_cast<signed_reg_t>(cpu.read_reg(rs2));
  [[unlikely]] if (divisor == 0) {
    cpu.write_reg(rd, static_cast<reg_t>(dividend));
  } else {
    cpu.write_reg(rd, dividend % divisor);
  }
#ifndef INTERPRETED
  if (rd != zero) {
    jit_div_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_MODULO, true);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_remu(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  auto const dividend = cpu.read_reg(rs1);
  auto const divisor = cpu.read_reg(rs2);
  [[unlikely]] if (divisor == 0) {
    cpu.write_reg(rd, dividend);
  } else {
    cpu.write_reg(rd, dividend % divisor);
  }
#ifndef INTERPRETED
  if (rd != zero) {
    jit_div_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_MODULO, false);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_mul(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, cpu.read_reg(rs1) * cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_MULT, false, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_mulh(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(
      rd, static_cast<reg_t>(
              (static_cast<wide_signed_reg_t>(cpu.read_reg_signed(rs1)) *
               static_cast<wide_signed_reg_t>(cpu.read_reg_signed(rs2))) >>
              32));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_mulh_op(jit, cpu, rs1, rs2, rd, true, true);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_mulhsu(CPU &cpu, Instruction const instruction,
                 [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd,
                static_cast<reg_t>(
                    (static_cast<wide_signed_reg_t>(cpu.read_reg_signed(rs1)) *
                     static_cast<wide_reg_t>(cpu.read_reg_signed(rs2))) >>
                    32));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_mulh_op(jit, cpu, rs1, rs2, rd, true, false);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_mulhu(CPU &cpu, Instruction const instruction,
                [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, static_cast<reg_t>(
                        (static_cast<wide_reg_t>(cpu.read_reg_signed(rs1)) *
                         static_cast<wide_reg_t>(cpu.read_reg_signed(rs2))) >>
                        32));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_mulh_op(jit, cpu, rs1, rs2, rd, false, false);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}