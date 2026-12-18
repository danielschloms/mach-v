/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V I base instruction set.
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

constexpr auto pc_increment = 4;

// --- Public function definitions ---

// Opcode OP

auto insn_add(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::add>(cpu, jit, "add", rd, rs1, rs2);
}

auto insn_sub(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::sub>(cpu, jit, "sub", rd, rs1, rs2);
}

auto insn_xor(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::xor_>(cpu, jit, "xor", rd, rs1, rs2);
}

auto insn_or(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
             reg_t const rs2) -> void {
  shape::op_rr<Op::or_>(cpu, jit, "or", rd, rs1, rs2);
}

auto insn_and(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::and_>(cpu, jit, "and", rd, rs1, rs2);
}

auto insn_sll(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::sll>(cpu, jit, "sll", rd, rs1, rs2);
}

auto insn_srl(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::srl>(cpu, jit, "srl", rd, rs1, rs2);
}

auto insn_sra(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::sra>(cpu, jit, "sra", rd, rs1, rs2);
}

auto insn_slt(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::set_rr<Cmp::lt>(cpu, jit, "slt", rd, rs1, rs2);
}

auto insn_sltu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::set_rr<Cmp::ltu>(cpu, jit, "sltu", rd, rs1, rs2);
}

// Opcode OP_IMM

auto insn_addi(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::op_ri<Op::add>(cpu, jit, "addi", rd, rs1, sign_extend(imm12, 12));
}

auto insn_subi(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::op_ri<Op::sub>(cpu, jit, "subi", rd, rs1, sign_extend(imm12, 12));
}

auto insn_xori(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::op_ri<Op::xor_>(cpu, jit, "xori", rd, rs1, sign_extend(imm12, 12));
}

auto insn_ori(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
  shape::op_ri<Op::or_>(cpu, jit, "ori", rd, rs1, sign_extend(imm12, 12));
}

auto insn_andi(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::op_ri<Op::and_>(cpu, jit, "andi", rd, rs1, sign_extend(imm12, 12));
}

auto insn_slli(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const shamtw) -> void {
  shape::op_ri<Op::sll>(cpu, jit, "slli", rd, rs1, shamtw);
}

auto insn_srli(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const shamtw) -> void {
  shape::op_ri<Op::srl>(cpu, jit, "srli", rd, rs1, shamtw);
}

auto insn_srai(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const shamtw) -> void {
  shape::op_ri<Op::sra>(cpu, jit, "srai", rd, rs1, shamtw);
}

auto insn_slti(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::set_ri<Cmp::lt>(cpu, jit, "slti", rd, rs1, sign_extend(imm12, 12));
}

auto insn_sltiu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
                reg_t const imm12) -> void {
  shape::set_ri<Cmp::ltu>(cpu, jit, "sltiu", rd, rs1, sign_extend(imm12, 12));
}

// Opcodes LUI, AUIPC

auto insn_lui(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const imm20)
    -> void {
  auto const simm = sign_extend(imm20, 32);
  shape::assign(cpu, jit, "lui", rd, simm, simm);
}

auto insn_auipc(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const imm20) -> void {
  auto const simm = sign_extend(imm20, 32);
  shape::assign(cpu, jit, "auipc", rd, cpu.pc + simm, simm);
}

// Opcode BRANCH

auto insn_beq(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1, reg_t const rs2,
              reg_t const bimm12) -> void {
  shape::branch<Cmp::eq>(cpu, jit, "beq", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_bne(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1, reg_t const rs2,
              reg_t const bimm12) -> void {
  shape::branch<Cmp::ne>(cpu, jit, "bne", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_blt(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1, reg_t const rs2,
              reg_t const bimm12) -> void {
  shape::branch<Cmp::lt>(cpu, jit, "blt", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_bge(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1, reg_t const rs2,
              reg_t const bimm12) -> void {
  shape::branch<Cmp::ge>(cpu, jit, "bge", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_bltu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1, reg_t const rs2,
               reg_t const bimm12) -> void {
  shape::branch<Cmp::ltu>(cpu, jit, "bltu", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_bgeu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1, reg_t const rs2,
               reg_t const bimm12) -> void {
  shape::branch<Cmp::geu>(cpu, jit, "bgeu", rs1, rs2, sign_extend(bimm12, 13));
}

// Opcode LOAD

auto insn_lb(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
             reg_t const imm12) -> void {
  shape::load<1, true>(cpu, jit, "lb", rd, rs1, sign_extend(imm12, 12));
}

auto insn_lbu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
  shape::load<1, false>(cpu, jit, "lbu", rd, rs1, sign_extend(imm12, 12));
}

auto insn_lh(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
             reg_t const imm12) -> void {
  shape::load<2, true>(cpu, jit, "lh", rd, rs1, sign_extend(imm12, 12));
}

auto insn_lhu(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
  shape::load<2, false>(cpu, jit, "lhu", rd, rs1, sign_extend(imm12, 12));
}

auto insn_lw(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
             reg_t const imm12) -> void {
  shape::load<4, true>(cpu, jit, "lw", rd, rs1, sign_extend(imm12, 12));
}

// Opcode STORE

auto insn_sb(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1, reg_t const rs2,
             reg_t const imm12) -> void {
  shape::store<1>(cpu, jit, "sb", rs2, rs1, sign_extend(imm12, 12));
}

auto insn_sh(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1, reg_t const rs2,
             reg_t const imm12) -> void {
  shape::store<2>(cpu, jit, "sh", rs2, rs1, sign_extend(imm12, 12));
}

auto insn_sw(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rs1, reg_t const rs2,
             reg_t const imm12) -> void {
  shape::store<4>(cpu, jit, "sw", rs2, rs1, sign_extend(imm12, 12));
}

// Opcodes JAL, JALR

auto insn_jal(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const jimm20)
    -> void {
  shape::jal(cpu, jit, "jal", rd, sign_extend(jimm20, 21));
}

auto insn_jalr(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::jalr(cpu, jit, "jalr", rd, rs1, sign_extend(imm12, 12));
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
  if (jit.enabled) {
    jit.translate_ecall(cpu, mtvec, mcause, m_environment_call_m);
  }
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
  if (jit.enabled) {
    jit.translate_csr_jump(cpu, mepc);
  }
#endif
  // Jump to mepc
  cpu.write_pc_abs(cpu.csrs[mepc]);
}
// NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

auto insn_wfi(CPU &cpu, gccjit::GCCJIT &jit) -> void {
  // TODO: For now implemented as NOP
  shape::nop(cpu, jit, "wfi");
}

// Opcode MISC-MEM

auto insn_fence(CPU &cpu, gccjit::GCCJIT &jit, [[maybe_unused]] reg_t const fm,
                [[maybe_unused]] reg_t const pred,
                [[maybe_unused]] reg_t const succ,
                [[maybe_unused]] reg_t const rs1,
                [[maybe_unused]] reg_t const rd) -> void {
  // TODO: For now implemented as NOP
  shape::nop(cpu, jit, "fence");
}
