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

// Opcode OP - I
auto insn_add(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, cpu.read_reg(rs1) + cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_PLUS, false, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_sub(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, cpu.read_reg(rs1) - cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_MINUS, false, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_xor(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, cpu.read_reg(rs1) + cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_BITWISE_XOR, false,
                  4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_or(CPU &cpu, Instruction const instruction, [[maybe_unused]] JIT &jit)
    -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, cpu.read_reg(rs1) | cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_BITWISE_OR, false,
                  4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_and(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, cpu.read_reg(rs1) & cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_BITWISE_AND, false,
                  4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_sll(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, cpu.read_reg(rs1) << cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_LSHIFT, false, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_srl(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, cpu.read_reg(rs1) >> cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_RSHIFT, false, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_sra(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) >>
                        cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_op(jit, cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_RSHIFT, true, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_slt(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) <
                        static_cast<signed_reg_t>(cpu.read_reg(rs2)));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_cmp_op(jit, cpu, rs1, rs2, rd, GCC_JIT_COMPARISON_LT, true, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_sltu(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  cpu.write_reg(rd, cpu.read_reg(rs1) < cpu.read_reg(rs2));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_binary_cmp_op(jit, cpu, rs1, rs2, rd, GCC_JIT_COMPARISON_LT, false, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

// Opcode OP_IMM
auto insn_addi(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const simm = sign_extend(imm, imm_width_I);
  cpu.write_reg(rd, cpu.read_reg(rs1) + simm);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_op(jit, cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_PLUS, false,
                      4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_subi(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const simm = sign_extend(imm, imm_width_I);
  cpu.write_reg(rd, cpu.read_reg(rs1) - simm);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_op(jit, cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_MINUS, false,
                      4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_xori(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const simm = sign_extend(imm, imm_width_I);
  cpu.write_reg(rd, cpu.read_reg(rs1) + simm);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_op(jit, cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_BITWISE_XOR,
                      false, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_ori(CPU &cpu, Instruction const instruction,
              [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const simm = sign_extend(imm, imm_width_I);
  cpu.write_reg(rd, cpu.read_reg(rs1) | simm);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_op(jit, cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_BITWISE_OR,
                      false, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_andi(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const simm = sign_extend(imm, imm_width_I);
  cpu.write_reg(rd, cpu.read_reg(rs1) & simm);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_op(jit, cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_BITWISE_AND,
                      false, 4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_slli(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const shamt = extract_bits(imm, 0, 5);
  cpu.write_reg(rd, cpu.read_reg(rs1) << shamt);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_op(jit, cpu, rs1, shamt, rd, GCC_JIT_BINARY_OP_LSHIFT, false,
                      4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_srli(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const shamt = extract_bits(imm, 0, 5);
  cpu.write_reg(rd, cpu.read_reg(rs1) >> shamt);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_op(jit, cpu, rs1, shamt, rd, GCC_JIT_BINARY_OP_RSHIFT, false,
                      4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_srai(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const shamt = extract_bits(imm, 0, 5);
  cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) >> shamt);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_op(jit, cpu, rs1, shamt, rd, GCC_JIT_BINARY_OP_RSHIFT, true,
                      4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_slti(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const simm = sign_extend(imm, imm_width_I);
  cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) <
                        static_cast<signed_reg_t>(simm));
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_cmp_op(jit, cpu, rs1, simm, rd, GCC_JIT_COMPARISON_LT, true,
                          4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}

auto insn_sltui(CPU &cpu, Instruction const instruction,
                [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const simm = sign_extend(imm, imm_width_I);
  cpu.write_reg(rd, cpu.read_reg(rs1) < simm);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_cmp_op(jit, cpu, rs1, simm, rd, GCC_JIT_COMPARISON_LT, false,
                          4);
  } else {
    jit_nop(jit, cpu, 4);
  }
#endif
  cpu.write_pc_rel(4);
}
