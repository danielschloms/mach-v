/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V I base instruction set.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <semihosting/semihosting.hpp>
#include <utility/utility.hpp>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// --- Private globals ---

constexpr auto pc_increment = 4;

namespace {
// Destination of loads into x0. A global instead of a local, as a local whose
// address escapes makes the compiler add a stack protector to the (hot) load
// functions.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
reg_t discard_register = 0;
} // namespace

// --- Private function declarations ---

// --- Public function definitions ---

// Opcode OP

auto insn_add(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) + cpu.read_reg(rs2));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    add {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_PLUS, false,
                         pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_sub(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) - cpu.read_reg(rs2));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    sub {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_MINUS, false,
                         pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_xor(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) ^ cpu.read_reg(rs2));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    xor {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_BITWISE_XOR,
                         false, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_or(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
             reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) | cpu.read_reg(rs2));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    or {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_BITWISE_OR, false,
                         pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_and(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) & cpu.read_reg(rs2));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    and {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_BITWISE_AND,
                         false, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_sll(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) << (cpu.read_reg(rs2) & (XLEN - 1)));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    sll {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_LSHIFT, false,
                         pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_srl(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) >> (cpu.read_reg(rs2) & (XLEN - 1)));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    srl {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_RSHIFT, false,
                         pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_sra(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) >>
                        (cpu.read_reg(rs2) & (XLEN - 1)));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    sra {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_RSHIFT, true,
                         pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_slt(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(
      rd, static_cast<reg_t>(static_cast<signed_reg_t>(cpu.read_reg(rs1)) <
                             static_cast<signed_reg_t>(cpu.read_reg(rs2))));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    slt {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_cmp(cpu, rs1, rs2, rd, GCC_JIT_COMPARISON_LT, true,
                             pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_sltu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, static_cast<reg_t>(cpu.read_reg(rs1) < cpu.read_reg(rs2)));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    sltu {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_cmp(cpu, rs1, rs2, rd, GCC_JIT_COMPARISON_LT, false,
                             pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

// Opcode OP_IMM

auto insn_addi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const imm12) -> void {
  auto const simm = sign_extend(imm12, 12);
  cpu.write_reg(rd, cpu.read_reg(rs1) + simm);
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    addi {}, {}, {}", abi_name_table[rd],
                  abi_name_table[rs1], static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm(cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_PLUS, false,
                             pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_subi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const imm12) -> void {
  auto const simm = sign_extend(imm12, 12);
  cpu.write_reg(rd, cpu.read_reg(rs1) - simm);
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    subi {}, {}, {}", abi_name_table[rd],
                  abi_name_table[rs1], static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm(cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_MINUS, false,
                             pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_xori(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const imm12) -> void {
  auto const simm = sign_extend(imm12, 12);
  cpu.write_reg(rd, cpu.read_reg(rs1) ^ simm);
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    xori {}, {}, {}", abi_name_table[rd],
                  abi_name_table[rs1], static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm(cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_BITWISE_XOR,
                             false, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_ori(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const imm12) -> void {
  auto const simm = sign_extend(imm12, 12);
  cpu.write_reg(rd, cpu.read_reg(rs1) | simm);
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    ori {}, {}, {}", abi_name_table[rd], abi_name_table[rs1],
                  static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm(cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_BITWISE_OR,
                             false, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_andi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const imm12) -> void {
  auto const simm = sign_extend(imm12, 12);
  cpu.write_reg(rd, cpu.read_reg(rs1) & simm);
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    andi {}, {}, {}", abi_name_table[rd],
                  abi_name_table[rs1], static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm(cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_BITWISE_AND,
                             false, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_slli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const shamtw) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) << shamtw);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    slli {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], shamtw);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm(cpu, rs1, shamtw, rd, GCC_JIT_BINARY_OP_LSHIFT,
                             false, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_srli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const shamtw) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) >> shamtw);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    srli {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], shamtw);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm(cpu, rs1, shamtw, rd, GCC_JIT_BINARY_OP_RSHIFT,
                             false, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_srai(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const shamtw) -> void {
  cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) >> shamtw);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    srai {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], shamtw);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm(cpu, rs1, shamtw, rd, GCC_JIT_BINARY_OP_RSHIFT,
                             true, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_slti(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const imm12) -> void {
  auto const simm = sign_extend(imm12, 12);
  cpu.write_reg(
      rd, static_cast<reg_t>(static_cast<signed_reg_t>(cpu.read_reg(rs1)) <
                             static_cast<signed_reg_t>(simm)));
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    slti {}, {}, {}", abi_name_table[rd],
                  abi_name_table[rs1], static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm_cmp(cpu, rs1, simm, rd, GCC_JIT_COMPARISON_LT,
                                 true, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_sltiu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const imm12) -> void {
  auto const simm = sign_extend(imm12, 12);
  cpu.write_reg(rd, static_cast<reg_t>(cpu.read_reg(rs1) < simm));
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    sltiu {}, {}, {}", abi_name_table[rd],
                  abi_name_table[rs1], static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary_imm_cmp(cpu, rs1, simm, rd, GCC_JIT_COMPARISON_LT,
                                 false, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

// Opcode LUI

auto insn_lui(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const imm20) -> void {
  auto const simm = sign_extend(imm20, 32);
  cpu.write_reg(rd, simm);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    lui {}, {}", abi_name_table[rd],
                                static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_assign(cpu, rd, simm, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

// Opcode AUIPC

auto insn_auipc(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const imm20) -> void {
  auto const simm = sign_extend(imm20, 32);
  cpu.write_reg(rd, cpu.pc + simm);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    auipc {}, {}", abi_name_table[rd],
                                static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_assign(cpu, rd, cpu.pc + simm, pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

// Opcode BRANCH

auto insn_beq(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
              reg_t const rs2, reg_t const bimm12) -> void {
  auto const taken = (cpu.read_reg(rs1) == cpu.read_reg(rs2));
  auto const taken_offset = sign_extend(bimm12, 13);
  auto const pc_offset = taken ? taken_offset : pc_increment;
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    beq {}, {} <0x{:x}>", abi_name_table[rs1],
                                abi_name_table[rs2], cpu.pc + taken_offset);
#endif
#ifndef INTERPRETED
  jit.translate_branch(cpu, rs1, rs2, taken_offset, pc_increment,
                       GCC_JIT_COMPARISON_EQ, false, taken);
#endif
  cpu.write_pc_rel(pc_offset);
}

auto insn_bne(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
              reg_t const rs2, reg_t const bimm12) -> void {
  auto const taken = (cpu.read_reg(rs1) != cpu.read_reg(rs2));
  auto const taken_offset = sign_extend(bimm12, 13);
  auto const pc_offset = taken ? taken_offset : pc_increment;
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    bne {}, {} <0x{:x}>", abi_name_table[rs1],
                                abi_name_table[rs2], cpu.pc + taken_offset);
#endif
#ifndef INTERPRETED
  jit.translate_branch(cpu, rs1, rs2, taken_offset, pc_increment,
                       GCC_JIT_COMPARISON_NE, false, taken);
#endif
  cpu.write_pc_rel(pc_offset);
}

auto insn_blt(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
              reg_t const rs2, reg_t const bimm12) -> void {
  auto const taken = (static_cast<signed_reg_t>(cpu.read_reg(rs1)) <
                      static_cast<signed_reg_t>(cpu.read_reg(rs2)));
  auto const taken_offset = sign_extend(bimm12, 13);
  auto const pc_offset = taken ? taken_offset : pc_increment;
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    blt {}, {} <0x{:x}>", abi_name_table[rs1],
                                abi_name_table[rs2], cpu.pc + taken_offset);
#endif
#ifndef INTERPRETED
  jit.translate_branch(cpu, rs1, rs2, taken_offset, pc_increment,
                       GCC_JIT_COMPARISON_LT, true, taken);
#endif
  cpu.write_pc_rel(pc_offset);
}

auto insn_bge(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
              reg_t const rs2, reg_t const bimm12) -> void {
  auto const taken = (static_cast<signed_reg_t>(cpu.read_reg(rs1)) >=
                      static_cast<signed_reg_t>(cpu.read_reg(rs2)));
  auto const taken_offset = sign_extend(bimm12, 13);
  auto const pc_offset = taken ? taken_offset : pc_increment;
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    bge {}, {} <0x{:x}>", abi_name_table[rs1],
                                abi_name_table[rs2], cpu.pc + taken_offset);
#endif
#ifndef INTERPRETED
  jit.translate_branch(cpu, rs1, rs2, taken_offset, pc_increment,
                       GCC_JIT_COMPARISON_GE, true, taken);
#endif
  cpu.write_pc_rel(pc_offset);
}

auto insn_bltu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
               reg_t const rs2, reg_t const bimm12) -> void {
  auto const taken = (cpu.read_reg(rs1) < cpu.read_reg(rs2));
  auto const taken_offset = sign_extend(bimm12, 13);
  auto const pc_offset = taken ? taken_offset : pc_increment;
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    bltu {}, {} <0x{:x}>", abi_name_table[rs1],
                                abi_name_table[rs2], cpu.pc + taken_offset);
#endif
#ifndef INTERPRETED
  jit.translate_branch(cpu, rs1, rs2, taken_offset, pc_increment,
                       GCC_JIT_COMPARISON_LT, false, taken);
#endif
  cpu.write_pc_rel(pc_offset);
}

auto insn_bgeu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
               reg_t const rs2, reg_t const bimm12) -> void {
  auto const taken = (cpu.read_reg(rs1) >= cpu.read_reg(rs2));
  auto const taken_offset = sign_extend(bimm12, 13);
  auto const pc_offset = taken ? taken_offset : pc_increment;
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    bgeu {}, {} <0x{:x}>", abi_name_table[rs1],
                                abi_name_table[rs2], cpu.pc + taken_offset);
#endif
#ifndef INTERPRETED
  jit.translate_branch(cpu, rs1, rs2, taken_offset, pc_increment,
                       GCC_JIT_COMPARISON_GE, false, taken);
#endif
  cpu.write_pc_rel(pc_offset);
}

// Opcode LOAD

auto insn_lb(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
             reg_t const rs1, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_load_bytes = 1;
  if (rd != zero) {
    MMU::mmu_read_to_reg(memory_address, cpu.reg_ptr(rd), n_load_bytes, true);
  } else {
    MMU::mmu_read_to_reg(memory_address, &discard_register, n_load_bytes, false);
  }
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    lb {}, {}({})", abi_name_table[rd],
                  static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_load(cpu, rd, rs1, simm, n_load_bytes, pc_increment, true);
  } else {
    // TODO: Reading can still cause side effects in memory mapped devices
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_lbu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_load_bytes = 1;
  if (rd != zero) {
    MMU::mmu_read_to_reg(memory_address, cpu.reg_ptr(rd), n_load_bytes, false);
  } else {
    MMU::mmu_read_to_reg(memory_address, &discard_register, n_load_bytes, false);
  }
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    lbu {}, {}({})", abi_name_table[rd],
                  static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_load(cpu, rd, rs1, simm, n_load_bytes, pc_increment, false);
  } else {
    // TODO: Reading can still cause side effects in memory mapped devices
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_lh(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
             reg_t const rs1, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_load_bytes = 2;
  if (rd != zero) {
    MMU::mmu_read_to_reg(memory_address, cpu.reg_ptr(rd), n_load_bytes, true);
  } else {
    MMU::mmu_read_to_reg(memory_address, &discard_register, n_load_bytes, false);
  }
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    lh {}, {}({})", abi_name_table[rd],
                  static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_load(cpu, rd, rs1, simm, n_load_bytes, pc_increment, true);
  } else {
    // TODO: Reading can still cause side effects in memory mapped devices
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_lhu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_load_bytes = 2;
  if (rd != zero) {
    MMU::mmu_read_to_reg(memory_address, cpu.reg_ptr(rd), n_load_bytes, false);
  } else {
    MMU::mmu_read_to_reg(memory_address, &discard_register, n_load_bytes, false);
  }
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    lhu {}, {}({})", abi_name_table[rd],
                  static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_load(cpu, rd, rs1, simm, n_load_bytes, pc_increment, false);
  } else {
    // TODO: Reading can still cause side effects in memory mapped devices
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_lw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
             reg_t const rs1, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_load_bytes = 4;
  if (rd != zero) {
    MMU::mmu_read_to_reg(memory_address, cpu.reg_ptr(rd), n_load_bytes, true);
  } else {
    MMU::mmu_read_to_reg(memory_address, &discard_register, n_load_bytes, false);
  }
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    lw {}, {}({})", abi_name_table[rd],
                  static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_load(cpu, rd, rs1, simm, n_load_bytes, pc_increment, true);
  } else {
    // TODO: Reading can still cause side effects in memory mapped devices
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

// Opcode STORE

auto insn_sb(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
             reg_t const rs2, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_store_bytes = 1;
  MMU::mmu_write(memory_address, cpu.reg_ptr(rs2), n_store_bytes);
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    sb {}, {}({})", abi_name_table[rs2],
                  static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif
#ifndef INTERPRETED
  jit.translate_store(cpu, rs2, rs1, simm, n_store_bytes, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_sh(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
             reg_t const rs2, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_store_bytes = 2;
  MMU::mmu_write(memory_address, cpu.reg_ptr(rs2), n_store_bytes);
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    sh {}, {}({})", abi_name_table[rs2],
                  static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif
#ifndef INTERPRETED
  jit.translate_store(cpu, rs2, rs1, simm, n_store_bytes, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_sw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
             reg_t const rs2, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_store_bytes = 4;
  MMU::mmu_write(memory_address, cpu.reg_ptr(rs2), n_store_bytes);
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    sw {}, {}({})", abi_name_table[rs2],
                  static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif
#ifndef INTERPRETED
  jit.translate_store(cpu, rs2, rs1, simm, n_store_bytes, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

// Opcode JAL

auto insn_jal(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const jimm20) -> void {
  auto const simm = sign_extend(jimm20, 21);
  cpu.write_reg(rd, cpu.pc + pc_increment);
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    jal {}, <0x{:08x}> (PC + {})", abi_name_table[rd],
                  cpu.pc + simm, static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  // When using a PC target map, we don't need to stop block creation on PC
  // relative jumps. Jumping into an already compiled block will simply cause a
  // valid direct chain. The only "downside" would be simple infinite loops
  // where we never break out of JIT execution, which are rarely useful
  jit.translate_jal(cpu, rd, simm, pc_increment);
#endif
  cpu.write_pc_rel(simm);
}

// Opcode JALR

auto insn_jalr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const imm12) -> void {
  auto const simm = sign_extend(imm12, 12);
  auto const link_pc = cpu.pc + pc_increment;
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    jalr {}, {}({})", abi_name_table[rd], simm,
                                abi_name_table[rs1], cpu.read_reg(rs1) + simm);
#endif
#ifndef INTERPRETED
  jit.done = true;
  jit.translate_jalr(cpu, rd, rs1, simm, pc_increment);
#endif
  cpu.write_pc_abs((cpu.read_reg(rs1) + simm) & ~reg_t{1});
  cpu.write_reg(rd, link_pc);
}

// Opcode SYSTEM

auto insn_ebreak(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void {
// TODO: now we just naively check PC - 4, but this does not consider a
// jump to EBREAK that skips the entry NOP
#ifdef PRINT_ASM
  cpu.asm_string += "    ebreak";
#endif
  if (Instruction entry_nop{}, exit_nop{};
      MMU::fetch(cpu.pc - pc_increment, entry_nop) &&
      entry_nop == semihosting_entry_nop &&
      MMU::fetch(cpu.pc + pc_increment, exit_nop) &&
      exit_nop == semihosting_exit_nop) {
    semihosting_call(cpu);
#ifndef INTERPRETED
    jit.done = true;
#endif
  }
  cpu.write_pc_rel(pc_increment);
}

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
auto insn_ecall(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void {
  // TODO: Differentiate between privilege levels
  cpu.csrs[mcause] = m_environment_call_m;
  cpu.csrs[mepc] = cpu.pc;
#ifdef PRINT_ASM
  cpu.asm_string += "    ecall";
#endif
#ifndef INTERPRETED
  jit.done = true;
  jit.translate_ecall(cpu, mtvec, mcause, m_environment_call_m);
#endif
  cpu.write_pc_abs(cpu.csrs[mtvec]);
}

auto insn_mret(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void {
  // Restore mstatus.MIE fro mstatus.MPIE
  // TODO: also do in JIT
  cpu.csrs[mstatus] &= ~(1_reg << mstatus_mie);
  auto const mpie_bit = (cpu.csrs[mstatus] & (1_reg << mstatus_mpie));
  cpu.csrs[mstatus] |= mpie_bit >> (mstatus_mpie - mstatus_mie);
#ifdef PRINT_ASM
  cpu.asm_string += "    mret";
#endif
#ifndef INTERPRETED
  jit.done = true;
  jit.translate_csr_jump(cpu, mepc);
#endif
  // Jump to mepc
  cpu.write_pc_abs(cpu.csrs[mepc]);
}
// NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

auto insn_wfi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void {
// TODO: For now implemented as NOP
#ifdef PRINT_ASM
  cpu.asm_string += "    wfi";
#endif
#ifndef INTERPRETED
  jit.translate_nop(cpu, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

// Opcode MISC-MEM

auto insn_fence(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const fm,
                reg_t const pred, reg_t const succ, reg_t const rs1,
                reg_t const rd) -> void {
  // TODO: For now implemented as NOP
  (void)fm;
  (void)pred;
  (void)succ;
  (void)rs1;
  (void)rd;
#ifdef PRINT_ASM
  cpu.asm_string += "    fence";
#endif
#ifndef INTERPRETED
  jit.translate_nop(cpu, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}