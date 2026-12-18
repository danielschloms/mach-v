/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V Zicsr extension.
 */

#include "instructions_common.hpp"
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/f_lib.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>

// --- Public function definitions ---

// Opcode SYSTEM

auto insn_csrrw(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
                reg_t const csr) -> void {
  shape::zicsr<csr_op_rw>(cpu, jit, "csrrw", rd, rs1, csr);
}

auto insn_csrrs(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
                reg_t const csr) -> void {
  shape::zicsr<csr_op_rs>(cpu, jit, "csrrs", rd, rs1, csr);
}

auto insn_csrrc(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
                reg_t const csr) -> void {
  shape::zicsr<csr_op_rc>(cpu, jit, "csrrc", rd, rs1, csr);
}

auto insn_csrrwi(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const csr,
                 reg_t const zimm5) -> void {
  shape::zicsr<csr_op_rw | csr_op_imm>(cpu, jit, "csrrwi", rd, zimm5, csr);
}

auto insn_csrrsi(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const csr,
                 reg_t const zimm5) -> void {
  shape::zicsr<csr_op_rs | csr_op_imm>(cpu, jit, "csrrsi", rd, zimm5, csr);
}

auto insn_csrrci(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const csr,
                 reg_t const zimm5) -> void {
  shape::zicsr<csr_op_rc | csr_op_imm>(cpu, jit, "csrrci", rd, zimm5, csr);
}
