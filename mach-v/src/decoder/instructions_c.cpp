/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V C extension.
 */

#include "instructions_common.hpp"
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <mmu/mmu.hpp>
#include <semihosting/semihosting.hpp>
#include <utility/utility.hpp>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

using shape::Cmp;
using shape::Op;

// --- Private globals ---

constexpr reg_t pc_increment = 2;

// --- Public function definitions ---

// rv_c

auto insn_c_add(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_n0,
                reg_t const c_rs2_n0) -> void {
  shape::op_rr<Op::add, pc_increment>(cpu, jit, "c.add", rd_rs1_n0, rd_rs1_n0,
                                      c_rs2_n0);
}

auto insn_c_addi(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_n0,
                 reg_t const c_nzimm6) -> void {
  shape::op_ri<Op::add, pc_increment>(cpu, jit, "c.addi", rd_rs1_n0, rd_rs1_n0,
                                      sign_extend(c_nzimm6, 6));
}

auto insn_c_addi16sp(CPU &cpu, gccjit::GCCJIT &jit, reg_t const c_nzimm10)
    -> void {
  shape::op_ri<Op::add, pc_increment>(cpu, jit, "c.addi16sp", sp, sp,
                                      sign_extend(c_nzimm10, 10));
}

auto insn_c_addi4spn(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_p,
                     reg_t const c_nzuimm10) -> void {
  shape::op_ri<Op::add, pc_increment>(cpu, jit, "c.addi4spn", rd_p, sp,
                                      c_nzuimm10);
}

auto insn_c_and(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {
  shape::op_rr<Op::and_, pc_increment>(cpu, jit, "c.and", rd_rs1_p, rd_rs1_p,
                                       rs2_p);
}

auto insn_c_andi(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_p,
                 reg_t const c_imm6) -> void {
  shape::op_ri<Op::and_, pc_increment>(cpu, jit, "c.andi", rd_rs1_p, rd_rs1_p,
                                       sign_extend(c_imm6, 6));
}

auto insn_c_beqz(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1_p,
                 reg_t const c_bimm9) -> void {
  shape::branch<Cmp::eq, pc_increment>(cpu, jit, "c.beqz", rs1_p, zero,
                                       sign_extend(c_bimm9, 9));
}

auto insn_c_bnez(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1_p,
                 reg_t const c_bimm9) -> void {
  shape::branch<Cmp::ne, pc_increment>(cpu, jit, "c.bnez", rs1_p, zero,
                                       sign_extend(c_bimm9, 9));
}

auto insn_c_ebreak(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void {
  // TODO: now we just naively check PC - 4, but this does not consider a
  // jump to EBREAK that skips the entry NOP
#ifdef PRINT_ASM
  cpu.asm_string += "    c.ebreak";
#endif
  if (Instruction entry_nop{}, exit_nop{};
      MMU::fetch(cpu.pc - 4, entry_nop) && entry_nop == semihosting_entry_nop &&
      MMU::fetch(cpu.pc + 2, exit_nop) && exit_nop == semihosting_exit_nop) {
    semihosting_call(cpu);
#ifndef INTERPRETED
    jit.done = true;
#endif
  }
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_j(CPU &cpu, gccjit::GCCJIT &jit, reg_t const c_imm12) -> void {
  shape::jal<pc_increment>(cpu, jit, "c.j", zero, sign_extend(c_imm12, 12));
}

auto insn_c_jalr(CPU &cpu, gccjit::GCCJIT &jit, reg_t const c_rs1_n0) -> void {
  shape::jalr<pc_increment>(cpu, jit, "c.jalr", ra, c_rs1_n0, 0);
}

auto insn_c_jr(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1_n0) -> void {
  shape::jalr<pc_increment>(cpu, jit, "c.jr", zero, rs1_n0, 0);
}

auto insn_c_li(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_n0,
               reg_t const c_imm6) -> void {
  auto const simm = sign_extend(c_imm6, 6);
  shape::assign<pc_increment>(cpu, jit, "c.li", rd_n0, simm, simm);
}

auto insn_c_lui(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_n2,
                reg_t const c_nzimm18) -> void {
  auto const simm = sign_extend(c_nzimm18, 18);
  shape::assign<pc_increment>(cpu, jit, "c.lui", rd_n2, simm, simm);
}

auto insn_c_lw(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_p,
               reg_t const rs1_p, reg_t const c_uimm7) -> void {
  shape::load<4, true, pc_increment>(cpu, jit, "c.lw", rd_p, rs1_p, c_uimm7);
}

auto insn_c_lwsp(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_n0,
                 reg_t const c_uimm8sp) -> void {
  shape::load<4, true, pc_increment>(cpu, jit, "c.lwsp", rd_n0, sp, c_uimm8sp);
}

auto insn_c_mv(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_n0,
               reg_t const c_rs2_n0) -> void {
  // rd = x0 + rs2
  shape::op_rr<Op::add, pc_increment>(cpu, jit, "c.mv", rd_n0, zero, c_rs2_n0);
}

auto insn_c_nop(CPU &cpu, gccjit::GCCJIT &jit,
                [[maybe_unused]] reg_t const c_nzimm6) -> void {
  // TODO: encodes HINTS
  shape::nop<pc_increment>(cpu, jit, "c.nop");
}

auto insn_c_or(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_p,
               reg_t const rs2_p) -> void {
  shape::op_rr<Op::or_, pc_increment>(cpu, jit, "c.or", rd_rs1_p, rd_rs1_p,
                                      rs2_p);
}

auto insn_c_sub(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {
  shape::op_rr<Op::sub, pc_increment>(cpu, jit, "c.sub", rd_rs1_p, rd_rs1_p,
                                      rs2_p);
}

auto insn_c_sw(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1_p,
               reg_t const rs2_p, reg_t const c_uimm7) -> void {
  shape::store<4, pc_increment>(cpu, jit, "c.sw", rs2_p, rs1_p, c_uimm7);
}

auto insn_c_swsp(CPU &cpu, gccjit::GCCJIT &jit, reg_t const c_rs2,
                 reg_t const c_uimm8sp_s) -> void {
  shape::store<4, pc_increment>(cpu, jit, "c.swsp", c_rs2, sp, c_uimm8sp_s);
}

auto insn_c_xor(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {
  shape::op_rr<Op::xor_, pc_increment>(cpu, jit, "c.xor", rd_rs1_p, rd_rs1_p,
                                       rs2_p);
}

// Extension: rv32_c

auto insn_c_jal(CPU &cpu, gccjit::GCCJIT &jit, reg_t const c_imm12) -> void {
  shape::jal<pc_increment>(cpu, jit, "c.jal", ra, sign_extend(c_imm12, 12));
}

// TODO: shamt[5] must be 0 for XLEN 32 (c.slli, c.srai, c.srli)

auto insn_c_slli(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_n0,
                 reg_t const c_nzuimm6) -> void {
  shape::op_ri<Op::sll, pc_increment>(cpu, jit, "c.slli", rd_rs1_n0, rd_rs1_n0,
                                      c_nzuimm6);
}

auto insn_c_srai(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_p,
                 reg_t const c_nzuimm5) -> void {
  shape::op_ri<Op::sra, pc_increment>(cpu, jit, "c.srai", rd_rs1_p, rd_rs1_p,
                                      c_nzuimm5);
}

auto insn_c_srli(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd_rs1_p,
                 reg_t const c_nzuimm5) -> void {
  shape::op_ri<Op::srl, pc_increment>(cpu, jit, "c.srli", rd_rs1_p, rd_rs1_p,
                                      c_nzuimm5);
}
