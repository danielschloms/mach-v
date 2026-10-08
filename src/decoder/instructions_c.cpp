/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V I base instruction set.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/decoder_util_v2.hpp>
#include <decoder/instructions.hpp>
#include <jit/jit.hpp>
#include <jit/jit_im.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <semihosting/semihosting.hpp>
#include <utility/utility.hpp>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// --- Private globals ---

constexpr auto pc_increment = 2;

// --- Private function declarations ---

// --- Public function definitions ---

auto insn_c_add(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_n0,
                reg_t const c_rs2_n0) -> void {
  cpu.write_reg(rd_rs1_n0, (cpu.read_reg(rd_rs1_n0) + cpu.read_reg(c_rs2_n0)));
#ifndef INTERPRETED
  jit_binary_op(jit, cpu, rd_rs1_n0, c_rs2_n0, rd_rs1_n0,
                GCC_JIT_BINARY_OP_PLUS, false, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_addi(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_n0,
                 reg_t const c_nzimm6) -> void {}

auto insn_c_addi16sp(CPU &cpu, [[maybe_unused]] JIT &jit,
                     reg_t const c_nzimm10hi, reg_t const c_nzimm10lo) -> void {

}

auto insn_c_addi4spn(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_p,
                     reg_t const c_nzuimm10) -> void {}

auto insn_c_and(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {}

auto insn_c_andi(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                 reg_t const c_imm6hi, reg_t const c_imm6lo) -> void {}

auto insn_c_beqz(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_p,
                 reg_t const c_bimm9lo, reg_t const c_bimm9hi) -> void {}

auto insn_c_bnez(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_p,
                 reg_t const c_bimm9lo, reg_t const c_bimm9hi) -> void {}

auto insn_c_ebreak(CPU &cpu, [[maybe_unused]] JIT &jit) -> void {}

auto insn_c_j(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_imm12)
    -> void {}

auto insn_c_jalr(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_rs1_n0)
    -> void {}

auto insn_c_jr(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_n0)
    -> void {}

auto insn_c_li(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n0,
               reg_t const c_imm6lo, reg_t const c_imm6hi) -> void {}

auto insn_c_lui(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n2,
                reg_t const c_nzimm18hi, reg_t const c_nzimm18lo) -> void {}

auto insn_c_lw(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_p,
               reg_t const rs1_p, reg_t const c_uimm7lo, reg_t const c_uimm7hi)
    -> void {}

auto insn_c_lwsp(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n0,
                 reg_t const c_uimm8sphi, reg_t const c_uimm8splo) -> void {}

auto insn_c_mv(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n0,
               reg_t const c_rs2_n0) -> void {}

auto insn_c_nop(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_nzimm6hi,
                reg_t const c_nzimm6lo) -> void {}

auto insn_c_or(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
               reg_t const rs2_p) -> void {}

auto insn_c_sub(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {}

auto insn_c_sw(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_p,
               reg_t const rs2_p, reg_t const c_uimm7lo, reg_t const c_uimm7hi)
    -> void {}

auto insn_c_swsp(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_rs2,
                 reg_t const c_uimm8sp_s) -> void {}

auto insn_c_xor(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {}
