// AUTO-GENERATED 2026-10-26 19:46:43.671423+00:00
// Extensions {'rv_system', 'rv_zifencei', 'rv_zicsr', 'rv_i', 'rv32_i', 'rv_f',
// 'rv_m'}

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/decoder_compressed.hpp>
#include <decoder/decoder_util_v2.hpp>
#include <decoder/instructions.hpp>
#include <jit/jit.hpp>
#include <jit/jit_im.hpp>
#include <jit/jit_zicsr.hpp>
#include <utility/utility.hpp>

auto decode(CPU &cpu, JIT &jit, Instruction const insn) -> void {
  if ((insn & 0x3) != 0x3) {
    decode_compressed(cpu, jit, insn);
    return;
  }

  switch (extract_bits(insn, 0, 7)) {
  // Decided at depth 0
  case 0x17:
    insn_auipc(cpu, jit, extract_rd(insn), extract_imm20(insn));
    return;
  case 0x7:
    insn_flw(cpu, jit, extract_rd(insn), extract_rs1(insn),
             extract_imm12(insn));
    return;
  case 0x43:
    insn_fmadd_s(&cpu, extract_rd(insn), extract_rs1(insn), extract_rs2(insn),
                 extract_rs3(insn), extract_rm(insn));
    return;
  case 0x47:
    insn_fmsub_s(&cpu, extract_rd(insn), extract_rs1(insn), extract_rs2(insn),
                 extract_rs3(insn), extract_rm(insn));
    return;
  case 0x4f:
    insn_fnmadd_s(&cpu, extract_rd(insn), extract_rs1(insn), extract_rs2(insn),
                  extract_rs3(insn), extract_rm(insn));
    return;
  case 0x4b:
    insn_fnmsub_s(&cpu, extract_rd(insn), extract_rs1(insn), extract_rs2(insn),
                  extract_rs3(insn), extract_rm(insn));
    return;
  case 0x27:
    insn_fsw(cpu, jit, extract_rs1(insn), extract_rs2(insn),
             extract_imm12hilo(insn));
    return;
  case 0x6f:
    insn_jal(cpu, jit, extract_rd(insn), extract_jimm20(insn));
    return;
  case 0x67:
    insn_jalr(cpu, jit, extract_rd(insn), extract_rs1(insn),
              extract_imm12(insn));
    return;
  case 0x37:
    insn_lui(cpu, jit, extract_rd(insn), extract_imm20(insn));
    return;
  case 0x33:
    switch (extract_bits(insn, 12, 3) | (extract_bits(insn, 25, 7) << 3)) {
    // Decided at depth 1
    case 0x0:
      insn_add(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0x7:
      insn_and(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0xc:
      insn_div(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0xd:
      insn_divu(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_rs2(insn));
      return;
    case 0x8:
      insn_mul(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0x9:
      insn_mulh(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_rs2(insn));
      return;
    case 0xa:
      insn_mulhsu(cpu, jit, extract_rd(insn), extract_rs1(insn),
                  extract_rs2(insn));
      return;
    case 0xb:
      insn_mulhu(cpu, jit, extract_rd(insn), extract_rs1(insn),
                 extract_rs2(insn));
      return;
    case 0x6:
      insn_or(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
      return;
    case 0xe:
      insn_rem(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0xf:
      insn_remu(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_rs2(insn));
      return;
    case 0x1:
      insn_sll(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0x2:
      insn_slt(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0x3:
      insn_sltu(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_rs2(insn));
      return;
    case 0x105:
      insn_sra(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0x5:
      insn_srl(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0x100:
      insn_sub(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    case 0x4:
      insn_xor(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_rs2(insn));
      return;
    default:
      // Illegal instruction
      return;
    }
    return;
  case 0x13:
    switch (extract_bits(insn, 12, 3)) {
    // Decided at depth 1
    case 0x0:
      insn_addi(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_imm12(insn));
      return;
    case 0x7:
      insn_andi(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_imm12(insn));
      return;
    case 0x6:
      insn_ori(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_imm12(insn));
      return;
    case 0x1:
      insn_slli(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_shamtw(insn));
      return;
    case 0x2:
      insn_slti(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_imm12(insn));
      return;
    case 0x3:
      insn_sltiu(cpu, jit, extract_rd(insn), extract_rs1(insn),
                 extract_imm12(insn));
      return;
    case 0x4:
      insn_xori(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_imm12(insn));
      return;
    case 0x5:
      switch (extract_bits(insn, 25, 7)) {
      // Decided at depth 2
      case 0x20:
        insn_srai(cpu, jit, extract_rd(insn), extract_rs1(insn),
                  extract_shamtw(insn));
        return;
      case 0x0:
        insn_srli(cpu, jit, extract_rd(insn), extract_rs1(insn),
                  extract_shamtw(insn));
        return;
      default:
        // Illegal instruction
        return;
      }
      return;
    default:
      // Illegal instruction
      return;
    }
    return;
  case 0x63:
    switch (extract_bits(insn, 12, 3)) {
    // Decided at depth 1
    case 0x0:
      insn_beq(cpu, jit, extract_rs1(insn), extract_rs2(insn),
               extract_bimm12hilo(insn));
      return;
    case 0x5:
      insn_bge(cpu, jit, extract_rs1(insn), extract_rs2(insn),
               extract_bimm12hilo(insn));
      return;
    case 0x7:
      insn_bgeu(cpu, jit, extract_rs1(insn), extract_rs2(insn),
                extract_bimm12hilo(insn));
      return;
    case 0x4:
      insn_blt(cpu, jit, extract_rs1(insn), extract_rs2(insn),
               extract_bimm12hilo(insn));
      return;
    case 0x6:
      insn_bltu(cpu, jit, extract_rs1(insn), extract_rs2(insn),
                extract_bimm12hilo(insn));
      return;
    case 0x1:
      insn_bne(cpu, jit, extract_rs1(insn), extract_rs2(insn),
               extract_bimm12hilo(insn));
      return;
    default:
      // Illegal instruction
      return;
    }
    return;
  case 0x73:
    switch (extract_bits(insn, 12, 3)) {
    // Decided at depth 1
    case 0x3:
      insn_csrrc(cpu, jit, extract_rd(insn), extract_rs1(insn),
                 extract_csr(insn));
      return;
    case 0x7:
      insn_csrrci(cpu, jit, extract_rd(insn), extract_csr(insn),
                  extract_zimm5(insn));
      return;
    case 0x2:
      insn_csrrs(cpu, jit, extract_rd(insn), extract_rs1(insn),
                 extract_csr(insn));
      return;
    case 0x6:
      insn_csrrsi(cpu, jit, extract_rd(insn), extract_csr(insn),
                  extract_zimm5(insn));
      return;
    case 0x1:
      insn_csrrw(cpu, jit, extract_rd(insn), extract_rs1(insn),
                 extract_csr(insn));
      return;
    case 0x5:
      insn_csrrwi(cpu, jit, extract_rd(insn), extract_csr(insn),
                  extract_zimm5(insn));
      return;
    case 0x0:
      switch (extract_bits(insn, 7, 5) | (extract_bits(insn, 15, 17) << 5)) {
      // Decided at depth 2
      case 0x400:
        insn_ebreak(cpu, jit);
        return;
      case 0x0:
        insn_ecall(cpu, jit);
        return;
      case 0xc0800:
        insn_mret(cpu, jit);
        return;
      case 0x41400:
        insn_wfi(cpu, jit);
        return;
      default:
        // Illegal instruction
        return;
      }
      return;
    default:
      // Illegal instruction
      return;
    }
    return;
  case 0x53:
    switch (extract_bits(insn, 25, 7)) {
    // Decided at depth 1
    case 0x0:
      insn_fadd_s(&cpu, extract_rd(insn), extract_rs1(insn), extract_rs2(insn),
                  extract_rm(insn));
      return;
    case 0xc:
      insn_fdiv_s(&cpu, extract_rd(insn), extract_rs1(insn), extract_rs2(insn),
                  extract_rm(insn));
      return;
    case 0x8:
      insn_fmul_s(&cpu, extract_rd(insn), extract_rs1(insn), extract_rs2(insn),
                  extract_rm(insn));
      return;
    case 0x78:
      insn_fmv_w_x(&cpu, extract_rd(insn), extract_rs1(insn));
      return;
    case 0x2c:
      insn_fsqrt_s(&cpu, extract_rd(insn), extract_rs1(insn), extract_rm(insn));
      return;
    case 0x4:
      insn_fsub_s(&cpu, extract_rd(insn), extract_rs1(insn), extract_rs2(insn),
                  extract_rm(insn));
      return;
    case 0x70:
      switch (extract_bits(insn, 12, 3) | (extract_bits(insn, 20, 5) << 3)) {
      // Decided at depth 2
      case 0x1:
        insn_fclass_s(&cpu, extract_rd(insn), extract_rs1(insn));
        return;
      case 0x0:
        insn_fmv_x_w(&cpu, extract_rd(insn), extract_rs1(insn));
        return;
      default:
        // Illegal instruction
        return;
      }
      return;
    case 0x68:
      switch (extract_bits(insn, 20, 5)) {
      // Decided at depth 2
      case 0x0:
        insn_fcvt_s_w(&cpu, extract_rd(insn), extract_rs1(insn),
                      extract_rm(insn));
        return;
      case 0x1:
        insn_fcvt_s_wu(&cpu, extract_rd(insn), extract_rs1(insn),
                       extract_rm(insn));
        return;
      default:
        // Illegal instruction
        return;
      }
      return;
    case 0x60:
      switch (extract_bits(insn, 20, 5)) {
      // Decided at depth 2
      case 0x0:
        insn_fcvt_w_s(&cpu, extract_rd(insn), extract_rs1(insn),
                      extract_rm(insn));
        return;
      case 0x1:
        insn_fcvt_wu_s(&cpu, extract_rd(insn), extract_rs1(insn),
                       extract_rm(insn));
        return;
      default:
        // Illegal instruction
        return;
      }
      return;
    case 0x50:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
      case 0x2:
        insn_feq_s(&cpu, extract_rd(insn), extract_rs1(insn),
                   extract_rs2(insn));
        return;
      case 0x0:
        insn_fle_s(&cpu, extract_rd(insn), extract_rs1(insn),
                   extract_rs2(insn));
        return;
      case 0x1:
        insn_flt_s(&cpu, extract_rd(insn), extract_rs1(insn),
                   extract_rs2(insn));
        return;
      default:
        // Illegal instruction
        return;
      }
      return;
    case 0x14:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
      case 0x1:
        insn_fmax_s(&cpu, extract_rd(insn), extract_rs1(insn),
                    extract_rs2(insn));
        return;
      case 0x0:
        insn_fmin_s(&cpu, extract_rd(insn), extract_rs1(insn),
                    extract_rs2(insn));
        return;
      default:
        // Illegal instruction
        return;
      }
      return;
    case 0x10:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
      case 0x0:
        insn_fsgnj_s(&cpu, extract_rd(insn), extract_rs1(insn),
                     extract_rs2(insn));
        return;
      case 0x1:
        insn_fsgnjn_s(&cpu, extract_rd(insn), extract_rs1(insn),
                      extract_rs2(insn));
        return;
      case 0x2:
        insn_fsgnjx_s(&cpu, extract_rd(insn), extract_rs1(insn),
                      extract_rs2(insn));
        return;
      default:
        // Illegal instruction
        return;
      }
      return;
    default:
      // Illegal instruction
      return;
    }
    return;
  case 0xf:
    switch (extract_bits(insn, 12, 3)) {
    // Decided at depth 1
    case 0x0:
      insn_fence(cpu, jit, extract_fm(insn), extract_pred(insn),
                 extract_succ(insn), extract_rs1(insn), extract_rd(insn));
      return;
    case 0x1:
      insn_fence_i(cpu, jit, extract_imm12(insn), extract_rs1(insn),
                   extract_rd(insn));
      return;
    default:
      // Illegal instruction
      return;
    }
    return;
  case 0x3:
    switch (extract_bits(insn, 12, 3)) {
    // Decided at depth 1
    case 0x0:
      insn_lb(cpu, jit, extract_rd(insn), extract_rs1(insn),
              extract_imm12(insn));
      return;
    case 0x4:
      insn_lbu(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_imm12(insn));
      return;
    case 0x1:
      insn_lh(cpu, jit, extract_rd(insn), extract_rs1(insn),
              extract_imm12(insn));
      return;
    case 0x5:
      insn_lhu(cpu, jit, extract_rd(insn), extract_rs1(insn),
               extract_imm12(insn));
      return;
    case 0x2:
      insn_lw(cpu, jit, extract_rd(insn), extract_rs1(insn),
              extract_imm12(insn));
      return;
    default:
      // Illegal instruction
      return;
    }
    return;
  case 0x23:
    switch (extract_bits(insn, 12, 3)) {
    // Decided at depth 1
    case 0x0:
      insn_sb(cpu, jit, extract_rs1(insn), extract_rs2(insn),
              extract_imm12hilo(insn));
      return;
    case 0x1:
      insn_sh(cpu, jit, extract_rs1(insn), extract_rs2(insn),
              extract_imm12hilo(insn));
      return;
    case 0x2:
      insn_sw(cpu, jit, extract_rs1(insn), extract_rs2(insn),
              extract_imm12hilo(insn));
      return;
    default:
      // Illegal instruction
      return;
    }
    return;
  default:
    // Illegal instruction
    return;
  }
}
