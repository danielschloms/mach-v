/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V Zicsr extension.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/translations.hpp>

// --- Private globals ---

constexpr auto pc_increment = 4;

// --- Private function declarations ---

// --- Public function definitions ---

// Opcode SYSTEM

auto insn_csrrw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const csr) -> void {
  auto const val = cpu.csrs[csr];
  cpu.csrs[csr] = cpu.read_reg(rs1);
  if (rd != 0) {
    cpu.write_reg(rd, val);
  }
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    csrrw {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], csr_name(csr));
#endif
#ifndef INTERPRETED
  translate_csrrw(jit, cpu, rs1, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrs(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const csr) -> void {
  auto const val = cpu.csrs[csr];
  if (rs1 != 0) {
    cpu.csrs[csr] |= cpu.read_reg(rs1);
  }
  cpu.write_reg(rd, val);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    csrrs {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], csr_name(csr));
#endif
#ifndef INTERPRETED
  translate_csrrs(jit, cpu, rs1, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrc(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const csr) -> void {
  auto const val = cpu.csrs[csr];
  if (rs1 != 0) {
    cpu.csrs[csr] &= ~cpu.read_reg(rs1);
  }
  cpu.write_reg(rd, val);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    csrrc {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], csr_name(csr));
#endif
#ifndef INTERPRETED
  translate_csrrc(jit, cpu, rs1, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrwi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const csr, reg_t const zimm5) -> void {
  auto const val = cpu.csrs[csr];
  cpu.csrs[csr] = zimm5;
  if (rd != 0) {
    cpu.write_reg(rd, val);
  }
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    csrrwi {}, {}, {}", abi_name_table[rd],
                                zimm5, csr_name(csr));
#endif
#ifndef INTERPRETED
  translate_csrrwi(jit, cpu, zimm5, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrsi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const csr, reg_t const zimm5) -> void {
  auto const val = cpu.csrs[csr];
  if (zimm5 != 0) {
    cpu.csrs[csr] |= zimm5;
  }
  cpu.write_reg(rd, val);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    csrrsi {}, {}, {}", abi_name_table[rd],
                                zimm5, csr_name(csr));
#endif
#ifndef INTERPRETED
  translate_csrrsi(jit, cpu, zimm5, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrci(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const csr, reg_t const zimm5) -> void {
  auto const val = cpu.csrs[csr];
  if (zimm5 != 0) {
    cpu.csrs[csr] &= ~zimm5;
  }
  cpu.write_reg(rd, val);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    csrrci {}, {}, {}", abi_name_table[rd],
                                zimm5, csr_name(csr));
#endif
#ifndef INTERPRETED
  translate_csrrci(jit, cpu, zimm5, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}