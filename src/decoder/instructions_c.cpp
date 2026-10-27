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

// rv_c

auto insn_c_add(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_n0,
                reg_t const c_rs2_n0) -> void {
  cpu.write_reg(rd_rs1_n0, (cpu.read_reg(rd_rs1_n0) + cpu.read_reg(c_rs2_n0)));
#ifndef INTERPRETED
  if (rd_rs1_n0 != zero) {
    jit_binary_op(jit, cpu, rd_rs1_n0, c_rs2_n0, rd_rs1_n0,
                  GCC_JIT_BINARY_OP_PLUS, false, pc_increment);
  } else {
    jit_nop(jit, cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_addi(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_n0,
                 reg_t const c_nzimm6) -> void {
  auto const simm = sign_extend(c_nzimm6, 6);
  cpu.write_reg(rd_rs1_n0, cpu.read_reg(rd_rs1_n0) + simm);
#ifndef INTERPRETED
  if (rd_rs1_n0 != zero) {
    jit_imm_binary_op(jit, cpu, rd_rs1_n0, simm, rd_rs1_n0,
                      GCC_JIT_BINARY_OP_PLUS, false, pc_increment);
  } else {
    jit_nop(jit, cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_addi16sp(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_nzimm10)
    -> void {
  auto const simm = sign_extend(c_nzimm10, 10);
  cpu.write_reg(sp, cpu.read_reg(sp) + simm);
#ifndef INTERPRETED
  jit_imm_binary_op(jit, cpu, sp, simm, sp, GCC_JIT_BINARY_OP_PLUS, false,
                    pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_addi4spn(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_p,
                     reg_t const c_nzuimm10) -> void {
  cpu.write_reg(rd_p, cpu.read_reg(sp) + c_nzuimm10);
#ifndef INTERPRETED
  jit_imm_binary_op(jit, cpu, sp, c_nzuimm10, rd_p, GCC_JIT_BINARY_OP_PLUS,
                    false, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_and(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {
  cpu.write_reg(rd_rs1_p, cpu.read_reg(rd_rs1_p) & cpu.read_reg(rs2_p));
#ifndef INTERPRETED
  if (rd_rs1_p == zero) {
    jit_nop(jit, cpu, pc_increment);
  } else {
    jit_binary_op(jit, cpu, rd_rs1_p, rs2_p, rd_rs1_p,
                  GCC_JIT_BINARY_OP_BITWISE_AND, false, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_andi(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                 reg_t const c_imm6) -> void {
  auto const simm = sign_extend(c_imm6, 6);
  cpu.write_reg(rd_rs1_p, cpu.read_reg(rd_rs1_p) & simm);
#ifndef INTERPRETED
  if (rd_rs1_p == zero) {
    jit_nop(jit, cpu, pc_increment);
  } else {
    jit_imm_binary_op(jit, cpu, rd_rs1_p, simm, rd_rs1_p,
                      GCC_JIT_BINARY_OP_BITWISE_AND, false, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_beqz(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_p,
                 reg_t const c_bimm9) -> void {
  auto const simm = sign_extend(c_bimm9, 9);
  auto const taken = cpu.read_reg(rs1_p) == 0;
  auto const pc_offset = taken ? simm : pc_increment;
#ifndef INTERPRETED
  jit.done = true;
  jit.end_branch = true;
  jit.jump_target_pc = cpu.pc + simm;
  // TODO: JIT function for zero comparison branches
  jit_branch_op(jit, cpu, rs1_p, zero, simm, pc_increment,
                GCC_JIT_COMPARISON_EQ, false);
#endif
  cpu.write_pc_rel(pc_offset);
}

auto insn_c_bnez(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_p,
                 reg_t const c_bimm9) -> void {
  auto const simm = sign_extend(c_bimm9, 9);
  auto const taken = cpu.read_reg(rs1_p) != 0;
  auto const pc_offset = taken ? simm : pc_increment;
#ifndef INTERPRETED
  jit.done = true;
  jit.end_branch = true;
  jit.jump_target_pc = cpu.pc + simm;
  // TODO: JIT function for zero comparison branches
  jit_branch_op(jit, cpu, rs1_p, zero, simm, pc_increment,
                GCC_JIT_COMPARISON_NE, false);
#endif
  cpu.write_pc_rel(pc_offset);
}

auto insn_c_ebreak(CPU &cpu, [[maybe_unused]] JIT &jit) -> void {
  // TODO: now we just naively check PC - 4, but this does not consider a
  // jump to EBREAK that skips the entry NOP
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

auto insn_c_j(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_imm12)
    -> void {
  auto const simm = sign_extend(c_imm12, 12);
#ifndef INTERPRETED
  jit.done = true;
  jit.end_pc_rel_jump = true;
  jit.jump_target_pc = cpu.pc + simm;
  jit_jal_op(jit, cpu, zero, simm, pc_increment);
#endif
  cpu.write_pc_rel(simm);
}

auto insn_c_jalr(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_rs1_n0)
    -> void {
  auto const link_pc = cpu.pc + pc_increment;
#ifndef INTERPRETED
  jit.done = true;
  jit_jalr_op(jit, cpu, ra, c_rs1_n0, 0, pc_increment);
#endif
  cpu.write_pc_abs(cpu.read_reg(c_rs1_n0));
  cpu.write_reg(ra, link_pc);
}

auto insn_c_jr(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_n0)
    -> void {
#ifndef INTERPRETED
  jit.done = true;
  jit_jalr_op(jit, cpu, zero, rs1_n0, 0, pc_increment);
#endif
  cpu.write_pc_abs(cpu.read_reg(rs1_n0));
}

auto insn_c_li(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n0,
               reg_t const c_imm6) -> void {
  auto const simm = sign_extend(c_imm6, 6);
  cpu.write_reg(rd_n0, simm);
#ifndef INTERPRETED
  // TODO: rd should be guaranteed nonzero
  jit_static_assignment(jit, cpu, rd_n0, simm, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_lui(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n2,
                reg_t const c_nzimm18) -> void {
  auto const simm = sign_extend(c_nzimm18, 18);
  cpu.write_reg(rd_n2, simm);
#ifndef INTERPRETED
  // TODO: rd should be guaranteed not 2
  jit_static_assignment(jit, cpu, rd_n2, simm, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_lw(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_p,
               reg_t const rs1_p, reg_t const c_uimm7) -> void {
  auto const memory_address = cpu.read_reg(rs1_p) + c_uimm7;
  constexpr auto n_load_bytes = 4;
  if (rd_p != zero) {
    MMU::mmu_read_to_reg(memory_address, cpu.reg_ptr(rd_p), n_load_bytes, true);
  } else {
    reg_t discard = 0;
    MMU::mmu_read(memory_address, &discard, n_load_bytes);
  }
#ifndef INTERPRETED
  if (rd_p != zero) {
    jit_load(jit, cpu, rd_p, rs1_p, c_uimm7, n_load_bytes, pc_increment, true);
  } else {
    // TODO: Reading can still cause side effects in memory mapped devices
    jit_nop(jit, cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_lwsp(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n0,
                 reg_t const c_uimm8sp) -> void {
  auto const memory_address = cpu.read_reg(sp) + c_uimm8sp;
  // TODO: rd is nonzero, check?
  MMU::mmu_read_to_reg(memory_address, cpu.reg_ptr(rd_n0), bytes_word, true);
#ifndef INTERPRETED
  jit_load(jit, cpu, rd_n0, sp, c_uimm8sp, bytes_word, pc_increment, true);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_mv(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n0,
               reg_t const c_rs2_n0) -> void {
  cpu.write_reg(rd_n0, cpu.read_reg(c_rs2_n0));
#ifndef INTERPRETED
  jit.done = jit.initialized;
  jit_binary_op(jit, cpu, zero, c_rs2_n0, rd_n0, GCC_JIT_BINARY_OP_PLUS, false,
                pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_nop(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_nzimm6)
    -> void {
  // TODO: encodes HINTS
  (void)c_nzimm6;
#ifndef INTERPRETED
  jit_nop(jit, cpu, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_or(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
               reg_t const rs2_p) -> void {
  cpu.write_reg(rd_rs1_p, cpu.read_reg(rd_rs1_p) | cpu.read_reg(rs2_p));
#ifndef INTERPRETED
  if (rd_rs1_p == zero) {
    jit_nop(jit, cpu, pc_increment);
  } else {
    jit_binary_op(jit, cpu, rd_rs1_p, rs2_p, rd_rs1_p,
                  GCC_JIT_BINARY_OP_BITWISE_OR, false, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_sub(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {
  cpu.write_reg(rd_rs1_p, cpu.read_reg(rd_rs1_p) - cpu.read_reg(rs2_p));
#ifndef INTERPRETED
  if (rd_rs1_p == zero) {
    jit_nop(jit, cpu, pc_increment);
  } else {
    jit_binary_op(jit, cpu, rd_rs1_p, rs2_p, rd_rs1_p, GCC_JIT_BINARY_OP_MINUS,
                  false, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_sw(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_p,
               reg_t const rs2_p, reg_t const c_uimm7) -> void {
  auto const memory_address = cpu.read_reg(rs1_p) + c_uimm7;
  constexpr auto n_store_bytes = 4;
  MMU::mmu_write(memory_address, cpu.reg_ptr(rs2_p), n_store_bytes);
#ifndef INTERPRETED
  jit_store(jit, cpu, rs2_p, rs1_p, c_uimm7, n_store_bytes, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_swsp(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_rs2,
                 reg_t const c_uimm8sp_s) -> void {
  auto const memory_address = cpu.read_reg(sp) + c_uimm8sp_s;
  constexpr auto n_store_bytes = 4;
  MMU::mmu_write(memory_address, cpu.reg_ptr(c_rs2), n_store_bytes);
#ifndef INTERPRETED
  jit_store(jit, cpu, c_rs2, sp, c_uimm8sp_s, n_store_bytes, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_xor(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                reg_t const rs2_p) -> void {
  cpu.write_reg(rd_rs1_p, cpu.read_reg(rd_rs1_p) ^ cpu.read_reg(rs2_p));
#ifndef INTERPRETED
  if (rd_rs1_p == zero) {
    jit_nop(jit, cpu, pc_increment);
  } else {
    jit_binary_op(jit, cpu, rd_rs1_p, rs2_p, rd_rs1_p,
                  GCC_JIT_BINARY_OP_BITWISE_XOR, false, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

// Extension: rv32_c

auto insn_c_jal(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_imm12)
    -> void {
  auto const simm = sign_extend(c_imm12, 12);
  auto const link_pc = cpu.pc + pc_increment;
#ifndef INTERPRETED
  jit.done = true;
  jit.end_pc_rel_jump = true;
  jit.jump_target_pc = cpu.pc + simm;
  jit_jal_op(jit, cpu, ra, simm, pc_increment);
#endif
  cpu.write_pc_rel(simm);
  cpu.write_reg(ra, link_pc);
}

auto insn_c_slli(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_n0,
                 reg_t const c_nzuimm6) -> void {
  // TODO: shamt[5] must be 0 for XLEN 32
  cpu.write_reg(rd_rs1_n0, cpu.read_reg(rd_rs1_n0) << c_nzuimm6);
#ifndef INTERPRETED
  // TODO: rd nonzero
  jit_imm_binary_op(jit, cpu, rd_rs1_n0, c_nzuimm6, rd_rs1_n0,
                    GCC_JIT_BINARY_OP_LSHIFT, false, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_srai(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                 reg_t const c_nzuimm5) -> void {
  // TODO: shamt[5] must be 0 for XLEN 32
  cpu.write_reg(rd_rs1_p,
                static_cast<signed_reg_t>(cpu.read_reg(rd_rs1_p)) >> c_nzuimm5);
#ifndef INTERPRETED
  if (rd_rs1_p != zero) {
    jit_imm_binary_op(jit, cpu, rd_rs1_p, c_nzuimm5, rd_rs1_p,
                      GCC_JIT_BINARY_OP_RSHIFT, true, pc_increment);
  } else {
    jit_nop(jit, cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_c_srli(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p,
                 reg_t const c_nzuimm5) -> void {
  // TODO: shamt[5] must be 0 for XLEN 32
  cpu.write_reg(rd_rs1_p, cpu.read_reg(rd_rs1_p) >> c_nzuimm5);
#ifndef INTERPRETED
  if (rd_rs1_p != zero) {
    jit_imm_binary_op(jit, cpu, rd_rs1_p, c_nzuimm5, rd_rs1_p,
                      GCC_JIT_BINARY_OP_RSHIFT, false, pc_increment);
  } else {
    jit_nop(jit, cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}
