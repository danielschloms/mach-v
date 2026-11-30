/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V Zicsr extension.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/f_lib.hpp>
#include <decoder/instructions.hpp>
#include <decoder/v_lib.hpp>
#include <jit/gccjit/gccjit.hpp>

// --- Private globals ---

constexpr auto pc_increment = 4;

// --- Private function declarations ---

// --- Public function definitions ---

// Opcode SYSTEM

auto insn_csrrw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const csr) -> void {
  // fflags, frm and fcsr are views of the same register
  if (is_float_csr(csr)) [[unlikely]] {
    insn_csr_float(cpu, jit, rd, rs1, csr, csr_op_rw);
    return;
  }
  // vxsat, vxrm and vcsr are views of the same state
  if (is_vector_csr(csr)) [[unlikely]] {
    insn_csr_vector(cpu, jit, rd, rs1, csr, csr_op_rw);
    return;
  }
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
  jit.translate_csrrw(cpu, rs1, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrs(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const csr) -> void {
  // fflags, frm and fcsr are views of the same register
  if (is_float_csr(csr)) [[unlikely]] {
    insn_csr_float(cpu, jit, rd, rs1, csr, csr_op_rs);
    return;
  }
  // vxsat, vxrm and vcsr are views of the same state
  if (is_vector_csr(csr)) [[unlikely]] {
    insn_csr_vector(cpu, jit, rd, rs1, csr, csr_op_rs);
    return;
  }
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
  jit.translate_csrrs(cpu, rs1, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrc(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const csr) -> void {
  // fflags, frm and fcsr are views of the same register
  if (is_float_csr(csr)) [[unlikely]] {
    insn_csr_float(cpu, jit, rd, rs1, csr, csr_op_rc);
    return;
  }
  // vxsat, vxrm and vcsr are views of the same state
  if (is_vector_csr(csr)) [[unlikely]] {
    insn_csr_vector(cpu, jit, rd, rs1, csr, csr_op_rc);
    return;
  }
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
  jit.translate_csrrc(cpu, rs1, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrwi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const csr, reg_t const zimm5) -> void {
  // fflags, frm and fcsr are views of the same register
  if (is_float_csr(csr)) [[unlikely]] {
    insn_csr_float(cpu, jit, rd, zimm5, csr, csr_op_rw | csr_op_imm);
    return;
  }
  // vxsat, vxrm and vcsr are views of the same state
  if (is_vector_csr(csr)) [[unlikely]] {
    insn_csr_vector(cpu, jit, rd, zimm5, csr, csr_op_rw | csr_op_imm);
    return;
  }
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
  jit.translate_csrrwi(cpu, zimm5, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrsi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const csr, reg_t const zimm5) -> void {
  // fflags, frm and fcsr are views of the same register
  if (is_float_csr(csr)) [[unlikely]] {
    insn_csr_float(cpu, jit, rd, zimm5, csr, csr_op_rs | csr_op_imm);
    return;
  }
  // vxsat, vxrm and vcsr are views of the same state
  if (is_vector_csr(csr)) [[unlikely]] {
    insn_csr_vector(cpu, jit, rd, zimm5, csr, csr_op_rs | csr_op_imm);
    return;
  }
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
  jit.translate_csrrsi(cpu, zimm5, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_csrrci(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const csr, reg_t const zimm5) -> void {
  // fflags, frm and fcsr are views of the same register
  if (is_float_csr(csr)) [[unlikely]] {
    insn_csr_float(cpu, jit, rd, zimm5, csr, csr_op_rc | csr_op_imm);
    return;
  }
  // vxsat, vxrm and vcsr are views of the same state
  if (is_vector_csr(csr)) [[unlikely]] {
    insn_csr_vector(cpu, jit, rd, zimm5, csr, csr_op_rc | csr_op_imm);
    return;
  }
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
  jit.translate_csrrci(cpu, zimm5, csr, rd);
#endif
  cpu.write_pc_rel(pc_increment);
}