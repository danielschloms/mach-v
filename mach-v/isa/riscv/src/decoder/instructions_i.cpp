/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V I base instruction set (RV32I, and
 * with XLEN 64 RV64I).
 */

#include "instructions_common.hpp"
#include <architecture/csr.hpp>
#include <architecture/riscv.hpp>
#include <architecture/trap.hpp>
#include <cpu/cpu.hpp>
#include <decoder/instructions.hpp>
#include <isa/fetch.hpp>
#include <isa/translator.hpp>
#include <semihosting/semihosting.hpp>
#include <utility/utility.hpp>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// --- Private globals ---

constexpr auto pc_increment = 4;

// An ebreak between these NOPs is a semihosting call:
// slli x0, x0, 0x1f; ebreak; srai x0, x0, 7
constexpr Instruction semihosting_entry_nop = 0x01f01013;
constexpr Instruction semihosting_exit_nop = 0x40705013;

// --- Public function definitions ---

// Opcode OP

auto insn_add(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::add>(cpu, jit, "add", rd, rs1, rs2);
}

auto insn_sub(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::sub>(cpu, jit, "sub", rd, rs1, rs2);
}

auto insn_xor(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::xor_>(cpu, jit, "xor", rd, rs1, rs2);
}

auto insn_or(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
             reg_t const rs2) -> void {
  shape::op_rr<Op::or_>(cpu, jit, "or", rd, rs1, rs2);
}

auto insn_and(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::and_>(cpu, jit, "and", rd, rs1, rs2);
}

auto insn_sll(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::sll>(cpu, jit, "sll", rd, rs1, rs2);
}

auto insn_srl(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::srl>(cpu, jit, "srl", rd, rs1, rs2);
}

auto insn_sra(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::op_rr<Op::sra>(cpu, jit, "sra", rd, rs1, rs2);
}

auto insn_slt(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const rs2) -> void {
  shape::set_rr<Cmp::lt>(cpu, jit, "slt", rd, rs1, rs2);
}

auto insn_sltu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::set_rr<Cmp::ltu>(cpu, jit, "sltu", rd, rs1, rs2);
}

// Opcode OP_IMM

auto insn_addi(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::op_ri<Op::add>(cpu, jit, "addi", rd, rs1, sign_extend(imm12, 12));
}

auto insn_xori(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::op_ri<Op::xor_>(cpu, jit, "xori", rd, rs1, sign_extend(imm12, 12));
}

auto insn_ori(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
  shape::op_ri<Op::or_>(cpu, jit, "ori", rd, rs1, sign_extend(imm12, 12));
}

auto insn_andi(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::op_ri<Op::and_>(cpu, jit, "andi", rd, rs1, sign_extend(imm12, 12));
}

auto insn_slli(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const shamt) -> void {
  shape::op_ri<Op::sll>(cpu, jit, "slli", rd, rs1, shamt);
}

auto insn_srli(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const shamt) -> void {
  shape::op_ri<Op::srl>(cpu, jit, "srli", rd, rs1, shamt);
}

auto insn_srai(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const shamt) -> void {
  shape::op_ri<Op::sra>(cpu, jit, "srai", rd, rs1, shamt);
}

auto insn_slti(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::set_ri<Cmp::lt>(cpu, jit, "slti", rd, rs1, sign_extend(imm12, 12));
}

auto insn_sltiu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const imm12) -> void {
  shape::set_ri<Cmp::ltu>(cpu, jit, "sltiu", rd, rs1, sign_extend(imm12, 12));
}

// Opcodes LUI, AUIPC

auto insn_lui(CPU &cpu, Translator &jit, reg_t const rd, reg_t const imm20)
    -> void {
  auto const simm = sign_extend(imm20, 32);
  shape::assign(cpu, jit, "lui", rd, simm, simm);
}

auto insn_auipc(CPU &cpu, Translator &jit, reg_t const rd, reg_t const imm20)
    -> void {
  auto const simm = sign_extend(imm20, 32);
  shape::assign(cpu, jit, "auipc", rd, cpu.pc + simm, simm);
}

// Opcode BRANCH

auto insn_beq(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
              reg_t const bimm12) -> void {
  shape::branch<Cmp::eq>(cpu, jit, "beq", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_bne(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
              reg_t const bimm12) -> void {
  shape::branch<Cmp::ne>(cpu, jit, "bne", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_blt(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
              reg_t const bimm12) -> void {
  shape::branch<Cmp::lt>(cpu, jit, "blt", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_bge(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
              reg_t const bimm12) -> void {
  shape::branch<Cmp::ge>(cpu, jit, "bge", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_bltu(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
               reg_t const bimm12) -> void {
  shape::branch<Cmp::ltu>(cpu, jit, "bltu", rs1, rs2, sign_extend(bimm12, 13));
}

auto insn_bgeu(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
               reg_t const bimm12) -> void {
  shape::branch<Cmp::geu>(cpu, jit, "bgeu", rs1, rs2, sign_extend(bimm12, 13));
}

// Opcode LOAD

auto insn_lb(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
             reg_t const imm12) -> void {
  shape::load<1, true>(cpu, jit, "lb", rd, rs1, sign_extend(imm12, 12));
}

auto insn_lbu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
  shape::load<1, false>(cpu, jit, "lbu", rd, rs1, sign_extend(imm12, 12));
}

auto insn_lh(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
             reg_t const imm12) -> void {
  shape::load<2, true>(cpu, jit, "lh", rd, rs1, sign_extend(imm12, 12));
}

auto insn_lhu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
  shape::load<2, false>(cpu, jit, "lhu", rd, rs1, sign_extend(imm12, 12));
}

auto insn_lw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
             reg_t const imm12) -> void {
  shape::load<4, true>(cpu, jit, "lw", rd, rs1, sign_extend(imm12, 12));
}

// Opcode STORE

auto insn_sb(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
             reg_t const imm12) -> void {
  shape::store<1>(cpu, jit, "sb", rs2, rs1, sign_extend(imm12, 12));
}

auto insn_sh(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
             reg_t const imm12) -> void {
  shape::store<2>(cpu, jit, "sh", rs2, rs1, sign_extend(imm12, 12));
}

auto insn_sw(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
             reg_t const imm12) -> void {
  shape::store<4>(cpu, jit, "sw", rs2, rs1, sign_extend(imm12, 12));
}

#if MACHV_XLEN == 64

// RV64I: doubleword loads and stores, and word operations on the low 32 bits
// with sign extended results

auto insn_lwu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
  shape::load<4, false>(cpu, jit, "lwu", rd, rs1, sign_extend(imm12, 12));
}

auto insn_ld(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
             reg_t const imm12) -> void {
  shape::load<8, false>(cpu, jit, "ld", rd, rs1, sign_extend(imm12, 12));
}

auto insn_sd(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
             reg_t const imm12) -> void {
  shape::store<8>(cpu, jit, "sd", rs2, rs1, sign_extend(imm12, 12));
}

// Opcode OP_IMM_32

auto insn_addiw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const imm12) -> void {
  shape::op_ri<Op::addw>(cpu, jit, "addiw", rd, rs1, sign_extend(imm12, 12));
}

auto insn_slliw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const shamtw) -> void {
  shape::op_ri<Op::sllw>(cpu, jit, "slliw", rd, rs1, shamtw);
}

auto insn_srliw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const shamtw) -> void {
  shape::op_ri<Op::srlw>(cpu, jit, "srliw", rd, rs1, shamtw);
}

auto insn_sraiw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const shamtw) -> void {
  shape::op_ri<Op::sraw>(cpu, jit, "sraiw", rd, rs1, shamtw);
}

// Opcode OP_32

auto insn_addw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::op_rr<Op::addw>(cpu, jit, "addw", rd, rs1, rs2);
}

auto insn_subw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::op_rr<Op::subw>(cpu, jit, "subw", rd, rs1, rs2);
}

auto insn_sllw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::op_rr<Op::sllw>(cpu, jit, "sllw", rd, rs1, rs2);
}

auto insn_srlw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::op_rr<Op::srlw>(cpu, jit, "srlw", rd, rs1, rs2);
}

auto insn_sraw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2) -> void {
  shape::op_rr<Op::sraw>(cpu, jit, "sraw", rd, rs1, rs2);
}

#endif

// Opcodes JAL, JALR

auto insn_jal(CPU &cpu, Translator &jit, reg_t const rd, reg_t const jimm20)
    -> void {
  shape::jal(cpu, jit, "jal", rd, sign_extend(jimm20, 21));
}

auto insn_jalr(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const imm12) -> void {
  shape::jalr(cpu, jit, "jalr", rd, rs1, sign_extend(imm12, 12));
}

// Opcode SYSTEM

auto insn_ebreak(CPU &cpu, Translator &jit) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += "    ebreak";
#endif
  // Not translated: ends the block before it, so it is always interpreted
  jit.end_block();
  // Only the instructions in memory count, not if the entry NOP was executed:
  // the specification does not distinguish a jump to the ebreak
  if (Instruction entry_nop{}, exit_nop{};
      isa::fetch(cpu.pc - pc_increment, entry_nop) &&
      entry_nop == semihosting_entry_nop &&
      isa::fetch(cpu.pc + pc_increment, exit_nop) &&
      exit_nop == semihosting_exit_nop) {
    // a0: operation number and result, a1: parameter
    cpu.state.write_reg(a0, semihosting::call(cpu.state.registers[a0],
                                              cpu.state.registers[a1]));
    cpu.write_pc_rel(pc_increment);
  } else {
    take_instruction_trap(&cpu, m_breakpoint, cpu.pc);
  }
}

auto insn_ecall(CPU &cpu, Translator &jit) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += "    ecall";
#endif
  jit.end_block();
  if (jit.enabled) {
    jit.translate_trap(cpu, m_environment_call_m, 0);
  }
  // TODO(T5.3): the cause depends on the privilege level
  take_instruction_trap(&cpu, m_environment_call_m, 0);
}

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
auto insn_mret(CPU &cpu, Translator &jit) -> void {
  // MIE = MPIE, MPIE = 1, MPP = M (the only privilege level). translate_mret()
  // does the same.
  auto const status = cpu.state.csrs[mstatus];
  auto const mie_bit =
      (status >> (mstatus_mpie - mstatus_mie)) & mstatus_mie_mask;
  cpu.state.csrs[mstatus] =
      (status & ~mstatus_mie_mask) | mie_bit | mstatus_mret_set;
#ifdef PRINT_ASM
  cpu.asm_string += "    mret";
#endif
  jit.end_block();
  if (jit.enabled) {
    jit.translate_mret(cpu);
  }
  // Jump to mepc
  cpu.write_pc_abs(cpu.state.csrs[mepc]);
}
// NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

auto insn_wfi(CPU &cpu, Translator &jit) -> void {
  // TODO(T5.4): wait for an interrupt. A NOP is allowed as well.
  shape::nop(cpu, jit, "wfi");
}

// Opcode MISC-MEM

auto insn_fence(CPU &cpu, Translator &jit, [[maybe_unused]] reg_t const fm,
                [[maybe_unused]] reg_t const pred,
                [[maybe_unused]] reg_t const succ,
                [[maybe_unused]] reg_t const rs1,
                [[maybe_unused]] reg_t const rd) -> void {
  // TODO(T10): order the accesses of several harts. A single one always sees
  // its own accesses in order.
  shape::nop(cpu, jit, "fence");
}
