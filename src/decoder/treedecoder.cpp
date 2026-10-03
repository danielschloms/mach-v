// AUTO-GENERATED 2026-10-03 19:09:28.065180+00:00
// Extensions {'rv_zicsr', 'rv_m', 'rv32_i', 'rv_i', 'rv_system'}

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdio>
#include <decoder/decoder_util_v2.hpp>
#include <decoder/instructions.hpp>
#include <jit/jit.hpp>
#include <jit/jit_im.hpp>
#include <jit/jit_zicsr.hpp>

auto decode(CPU &cpu, JIT &jit, Instruction const insn) -> void {
  switch (insn & 0x7f) {
  // Decided at depth 0
  case 0x17:
    insn_auipc(cpu, jit, extract_rd(insn), extract_imm20(insn));
    break;
  case 0xf:
    insn_fence(cpu, jit, extract_fm(insn), extract_pred(insn), extract_succ(insn), extract_rs1(insn), extract_rd(insn));
    break;
  case 0x6f:
    insn_jal(cpu, jit, extract_rd(insn), extract_jimm20(insn));
    break;
  case 0x67:
    insn_jalr(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
    break;
  case 0x37:
    insn_lui(cpu, jit, extract_rd(insn), extract_imm20(insn));
    break;
  case 0x33:
    switch (insn & 0xfe007000) {
    // Decided at depth 1
    case 0x0:
      insn_add(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x7000:
      insn_and(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x2004000:
      insn_div(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x2005000:
      insn_divu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x2000000:
      insn_mul(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x2001000:
      insn_mulh(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x2002000:
      insn_mulhsu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x2003000:
      insn_mulhu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x6000:
      insn_or(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x2006000:
      insn_rem(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x2007000:
      insn_remu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x1000:
      insn_sll(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x2000:
      insn_slt(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x3000:
      insn_sltu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x40005000:
      insn_sra(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x5000:
      insn_srl(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x40000000:
      insn_sub(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    case 0x4000:
      insn_xor(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      break;
    default:
      // Illegal instruction
      break;
    }
  break;
  case 0x13:
    switch (insn & 0x7000) {
    // Decided at depth 1
    case 0x0:
      insn_addi(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x7000:
      insn_andi(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x6000:
      insn_ori(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x1000:
      insn_slli(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_shamtw(insn));
      break;
    case 0x2000:
      insn_slti(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x3000:
      insn_sltiu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x4000:
      insn_xori(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x5000:
      switch (insn & 0xfe000000) {
      // Decided at depth 2
      case 0x40000000:
        insn_srai(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_shamtw(insn));
        break;
      case 0x0:
        insn_srli(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_shamtw(insn));
        break;
      default:
        // Illegal instruction
        break;
      }
    break;
    default:
      // Illegal instruction
      break;
    }
  break;
  case 0x63:
    switch (insn & 0x7000) {
    // Decided at depth 1
    case 0x0:
      insn_beq(cpu, jit, extract_bimm12hi(insn), extract_rs1(insn), extract_rs2(insn), extract_bimm12lo(insn));
      break;
    case 0x5000:
      insn_bge(cpu, jit, extract_bimm12hi(insn), extract_rs1(insn), extract_rs2(insn), extract_bimm12lo(insn));
      break;
    case 0x7000:
      insn_bgeu(cpu, jit, extract_bimm12hi(insn), extract_rs1(insn), extract_rs2(insn), extract_bimm12lo(insn));
      break;
    case 0x4000:
      insn_blt(cpu, jit, extract_bimm12hi(insn), extract_rs1(insn), extract_rs2(insn), extract_bimm12lo(insn));
      break;
    case 0x6000:
      insn_bltu(cpu, jit, extract_bimm12hi(insn), extract_rs1(insn), extract_rs2(insn), extract_bimm12lo(insn));
      break;
    case 0x1000:
      insn_bne(cpu, jit, extract_bimm12hi(insn), extract_rs1(insn), extract_rs2(insn), extract_bimm12lo(insn));
      break;
    default:
      // Illegal instruction
      break;
    }
  break;
  case 0x73:
    switch (insn & 0x7000) {
    // Decided at depth 1
    case 0x3000:
      insn_csrrc(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_csr(insn));
      break;
    case 0x7000:
      insn_csrrci(cpu, jit, extract_rd(insn), extract_csr(insn), extract_zimm5(insn));
      break;
    case 0x2000:
      insn_csrrs(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_csr(insn));
      break;
    case 0x6000:
      insn_csrrsi(cpu, jit, extract_rd(insn), extract_csr(insn), extract_zimm5(insn));
      break;
    case 0x1000:
      insn_csrrw(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_csr(insn));
      break;
    case 0x5000:
      insn_csrrwi(cpu, jit, extract_rd(insn), extract_csr(insn), extract_zimm5(insn));
      break;
    case 0x0:
      switch (insn & 0xffff8f80) {
      // Decided at depth 2
      case 0x100000:
        insn_ebreak(cpu, jit);
        break;
      case 0x0:
        insn_ecall(cpu, jit);
        break;
      case 0x30200000:
        insn_mret(cpu, jit);
        break;
      case 0x10500000:
        insn_wfi(cpu, jit);
        break;
      default:
        // Illegal instruction
        break;
      }
    break;
    default:
      // Illegal instruction
      break;
    }
  break;
  case 0x3:
    switch (insn & 0x7000) {
    // Decided at depth 1
    case 0x0:
      insn_lb(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x4000:
      insn_lbu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x1000:
      insn_lh(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x5000:
      insn_lhu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    case 0x2000:
      insn_lw(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
      break;
    default:
      // Illegal instruction
      break;
    }
  break;
  case 0x23:
    switch (insn & 0x7000) {
    // Decided at depth 1
    case 0x0:
      insn_sb(cpu, jit, extract_imm12hi(insn), extract_rs1(insn), extract_rs2(insn), extract_imm12lo(insn));
      break;
    case 0x1000:
      insn_sh(cpu, jit, extract_imm12hi(insn), extract_rs1(insn), extract_rs2(insn), extract_imm12lo(insn));
      break;
    case 0x2000:
      insn_sw(cpu, jit, extract_imm12hi(insn), extract_rs1(insn), extract_rs2(insn), extract_imm12lo(insn));
      break;
    default:
      // Illegal instruction
      break;
    }
  break;
  default:
    // Illegal instruction
    break;
  }
}
