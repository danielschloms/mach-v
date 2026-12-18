/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V M extension.
 */

#include "instructions_common.hpp"
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

using shape::Op;

// --- Public function definitions ---

auto insn_div(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::div>(cpu, jit, "div", rd, rs1, rs2);
}

auto insn_divu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::op_rr<Op::divu>(cpu, jit, "divu", rd, rs1, rs2);
}

auto insn_rem(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::rem>(cpu, jit, "rem", rd, rs1, rs2);
}

auto insn_remu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::op_rr<Op::remu>(cpu, jit, "remu", rd, rs1, rs2);
}

auto insn_mul(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::mul>(cpu, jit, "mul", rd, rs1, rs2);
}

auto insn_mulh(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::op_rr<Op::mulh>(cpu, jit, "mulh", rd, rs1, rs2);
}

auto insn_mulhsu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2) -> void {
  shape::op_rr<Op::mulhsu>(cpu, jit, "mulhsu", rd, rs1, rs2);
}

auto insn_mulhu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
  shape::op_rr<Op::mulhu>(cpu, jit, "mulhu", rd, rs1, rs2);
}
