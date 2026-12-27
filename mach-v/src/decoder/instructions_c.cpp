/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V C extension (RV32C, and with XLEN 64
 * RV64C).
 */

#include "instructions_common.hpp"
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cpu/trap.hpp>
#include <decoder/instructions.hpp>
#include <jit/translator.hpp>
#include <mmu/mmu.hpp>
#include <semihosting/semihosting.hpp>
#include <utility/utility.hpp>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// --- Private globals ---

constexpr reg_t pc_increment = 2;

// --- Public function definitions ---

// rv_c

auto insn_c_add(CPU &cpu, Translator &jit, reg_t const rd_rs1_n0,
                reg_t const c_rs2_n0) -> void {
  shape::op_rr<Op::add, pc_increment>(cpu, jit, "c.add", rd_rs1_n0, rd_rs1_n0,
                                      c_rs2_n0);
}

auto insn_c_addi(CPU &cpu, Translator &jit, reg_t const rd_rs1_n0,
                 reg_t const c_nzimm6) -> void {
  shape::op_ri<Op::add, pc_increment>(cpu, jit, "c.addi", rd_rs1_n0, rd_rs1_n0,
                                      sign_extend(c_nzimm6, 6));
}

auto insn_c_addi16sp(CPU &cpu, Translator &jit, reg_t const c_nzimm10) -> void {
  shape::op_ri<Op::add, pc_increment>(cpu, jit, "c.addi16sp", sp, sp,
                                      sign_extend(c_nzimm10, 10));
}

auto insn_c_addi4spn(CPU &cpu, Translator &jit, reg_t const rd_p,
                     reg_t const c_nzuimm10) -> void {
  shape::op_ri<Op::add, pc_increment>(cpu, jit, "c.addi4spn", rd_p, sp,
                                      c_nzuimm10);
}

auto insn_c_and(CPU &cpu, Translator &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {
  shape::op_rr<Op::and_, pc_increment>(cpu, jit, "c.and", rd_rs1_p, rd_rs1_p,
                                       rs2_p);
}

auto insn_c_andi(CPU &cpu, Translator &jit, reg_t const rd_rs1_p,
                 reg_t const c_imm6) -> void {
  shape::op_ri<Op::and_, pc_increment>(cpu, jit, "c.andi", rd_rs1_p, rd_rs1_p,
                                       sign_extend(c_imm6, 6));
}

auto insn_c_beqz(CPU &cpu, Translator &jit, reg_t const rs1_p,
                 reg_t const c_bimm9) -> void {
  shape::branch<Cmp::eq, pc_increment>(cpu, jit, "c.beqz", rs1_p, zero,
                                       sign_extend(c_bimm9, 9));
}

auto insn_c_bnez(CPU &cpu, Translator &jit, reg_t const rs1_p,
                 reg_t const c_bimm9) -> void {
  shape::branch<Cmp::ne, pc_increment>(cpu, jit, "c.bnez", rs1_p, zero,
                                       sign_extend(c_bimm9, 9));
}

auto insn_c_ebreak(CPU &cpu, Translator &jit) -> void {
  // TODO: now we just naively check PC - 4, but this does not consider a
  // jump to EBREAK that skips the entry NOP
#ifdef PRINT_ASM
  cpu.asm_string += "    c.ebreak";
#endif
  // Not translated: ends the block before it, so it is always interpreted
  jit.end_block();
  if (Instruction entry_nop{}, exit_nop{};
      MMU::fetch(cpu.pc - 4, entry_nop) && entry_nop == semihosting_entry_nop &&
      MMU::fetch(cpu.pc + 2, exit_nop) && exit_nop == semihosting_exit_nop) {
    semihosting_call(cpu);
    cpu.write_pc_rel(pc_increment);
  } else {
    take_instruction_trap(&cpu, m_breakpoint, cpu.pc);
  }
}

auto insn_c_j(CPU &cpu, Translator &jit, reg_t const c_imm12) -> void {
  shape::jal<pc_increment>(cpu, jit, "c.j", zero, sign_extend(c_imm12, 12));
}

auto insn_c_jalr(CPU &cpu, Translator &jit, reg_t const c_rs1_n0) -> void {
  shape::jalr<pc_increment>(cpu, jit, "c.jalr", ra, c_rs1_n0, 0);
}

auto insn_c_jr(CPU &cpu, Translator &jit, reg_t const rs1_n0) -> void {
  shape::jalr<pc_increment>(cpu, jit, "c.jr", zero, rs1_n0, 0);
}

auto insn_c_li(CPU &cpu, Translator &jit, reg_t const rd_n0, reg_t const c_imm6)
    -> void {
  auto const simm = sign_extend(c_imm6, 6);
  shape::assign<pc_increment>(cpu, jit, "c.li", rd_n0, simm, simm);
}

auto insn_c_lui(CPU &cpu, Translator &jit, reg_t const rd_n2,
                reg_t const c_nzimm18) -> void {
  auto const simm = sign_extend(c_nzimm18, 18);
  shape::assign<pc_increment>(cpu, jit, "c.lui", rd_n2, simm, simm);
}

auto insn_c_lw(CPU &cpu, Translator &jit, reg_t const rd_p, reg_t const rs1_p,
               reg_t const c_uimm7) -> void {
  shape::load<4, true, pc_increment>(cpu, jit, "c.lw", rd_p, rs1_p, c_uimm7);
}

auto insn_c_lwsp(CPU &cpu, Translator &jit, reg_t const rd_n0,
                 reg_t const c_uimm8sp) -> void {
  shape::load<4, true, pc_increment>(cpu, jit, "c.lwsp", rd_n0, sp, c_uimm8sp);
}

auto insn_c_mv(CPU &cpu, Translator &jit, reg_t const rd_n0,
               reg_t const c_rs2_n0) -> void {
  // rd = x0 + rs2
  shape::op_rr<Op::add, pc_increment>(cpu, jit, "c.mv", rd_n0, zero, c_rs2_n0);
}

auto insn_c_nop(CPU &cpu, Translator &jit,
                [[maybe_unused]] reg_t const c_nzimm6) -> void {
  // A HINT if the immediate is not 0, which may be ignored
  shape::nop<pc_increment>(cpu, jit, "c.nop");
}

auto insn_c_or(CPU &cpu, Translator &jit, reg_t const rd_rs1_p,
               reg_t const rs2_p) -> void {
  shape::op_rr<Op::or_, pc_increment>(cpu, jit, "c.or", rd_rs1_p, rd_rs1_p,
                                      rs2_p);
}

auto insn_c_sub(CPU &cpu, Translator &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {
  shape::op_rr<Op::sub, pc_increment>(cpu, jit, "c.sub", rd_rs1_p, rd_rs1_p,
                                      rs2_p);
}

auto insn_c_sw(CPU &cpu, Translator &jit, reg_t const rs1_p, reg_t const rs2_p,
               reg_t const c_uimm7) -> void {
  shape::store<4, pc_increment>(cpu, jit, "c.sw", rs2_p, rs1_p, c_uimm7);
}

auto insn_c_swsp(CPU &cpu, Translator &jit, reg_t const c_rs2,
                 reg_t const c_uimm8sp_s) -> void {
  shape::store<4, pc_increment>(cpu, jit, "c.swsp", c_rs2, sp, c_uimm8sp_s);
}

auto insn_c_xor(CPU &cpu, Translator &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {
  shape::op_rr<Op::xor_, pc_increment>(cpu, jit, "c.xor", rd_rs1_p, rd_rs1_p,
                                       rs2_p);
}

// Shifts: shamt is 5 bits on RV32 (shamt[5] is reserved, the decoder of RV32
// only accepts 0), 6 bits on RV64

auto insn_c_slli(CPU &cpu, Translator &jit, reg_t const rd_rs1_n0,
                 reg_t const c_nzuimm6) -> void {
  shape::op_ri<Op::sll, pc_increment>(cpu, jit, "c.slli", rd_rs1_n0, rd_rs1_n0,
                                      c_nzuimm6);
}

auto insn_c_srai(CPU &cpu, Translator &jit, reg_t const rd_rs1_p,
                 reg_t const c_nzuimm) -> void {
  shape::op_ri<Op::sra, pc_increment>(cpu, jit, "c.srai", rd_rs1_p, rd_rs1_p,
                                      c_nzuimm);
}

auto insn_c_srli(CPU &cpu, Translator &jit, reg_t const rd_rs1_p,
                 reg_t const c_nzuimm) -> void {
  shape::op_ri<Op::srl, pc_increment>(cpu, jit, "c.srli", rd_rs1_p, rd_rs1_p,
                                      c_nzuimm);
}

#if MACHV_XLEN == 32

// rv32_c

auto insn_c_jal(CPU &cpu, Translator &jit, reg_t const c_imm12) -> void {
  shape::jal<pc_increment>(cpu, jit, "c.jal", ra, sign_extend(c_imm12, 12));
}

#else

// rv64_c: doubleword loads and stores, word operations. c.addiw has the
// encoding of c.jal.

auto insn_c_ld(CPU &cpu, Translator &jit, reg_t const rd_p, reg_t const rs1_p,
               reg_t const c_uimm8) -> void {
  shape::load<8, false, pc_increment>(cpu, jit, "c.ld", rd_p, rs1_p, c_uimm8);
}

auto insn_c_ldsp(CPU &cpu, Translator &jit, reg_t const rd_n0,
                 reg_t const c_uimm9sp) -> void {
  shape::load<8, false, pc_increment>(cpu, jit, "c.ldsp", rd_n0, sp, c_uimm9sp);
}

auto insn_c_sd(CPU &cpu, Translator &jit, reg_t const rs1_p, reg_t const rs2_p,
               reg_t const c_uimm8) -> void {
  shape::store<8, pc_increment>(cpu, jit, "c.sd", rs2_p, rs1_p, c_uimm8);
}

auto insn_c_sdsp(CPU &cpu, Translator &jit, reg_t const c_rs2,
                 reg_t const c_uimm9sp_s) -> void {
  shape::store<8, pc_increment>(cpu, jit, "c.sdsp", c_rs2, sp, c_uimm9sp_s);
}

auto insn_c_addiw(CPU &cpu, Translator &jit, reg_t const rd_rs1_n0,
                  reg_t const c_imm6) -> void {
  shape::op_ri<Op::addw, pc_increment>(cpu, jit, "c.addiw", rd_rs1_n0,
                                       rd_rs1_n0, sign_extend(c_imm6, 6));
}

auto insn_c_addw(CPU &cpu, Translator &jit, reg_t const rd_rs1_p,
                 reg_t const rs2_p) -> void {
  shape::op_rr<Op::addw, pc_increment>(cpu, jit, "c.addw", rd_rs1_p, rd_rs1_p,
                                       rs2_p);
}

auto insn_c_subw(CPU &cpu, Translator &jit, reg_t const rd_rs1_p,
                 reg_t const rs2_p) -> void {
  shape::op_rr<Op::subw, pc_increment>(cpu, jit, "c.subw", rd_rs1_p, rd_rs1_p,
                                       rs2_p);
}

#endif
