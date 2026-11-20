// AUTO-GENERATED 2026-10-28 13:47:21.787307+00:00
// Extensions {'rv_zifencei', 'rv_zicsr', 'rv32_i', 'rv32_c', 'rv_system',
// 'rv_m', 'rv_c', 'rv_i'}

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/decoder_util.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/translations.hpp>
#include <utility/utility.hpp>
#ifdef PRINT_ASM
#include <format>
#include <string>
#endif

auto decode(CPU &cpu, gccjit::GCCJIT &jit, Instruction const insn) -> void {

#ifdef PRINT_ASM
  auto const compressed = (insn & 3) != 3;
  if (compressed) {
    cpu.asm_string = std::format("{:08x}    {:04x}", cpu.pc, insn);
  } else {
    cpu.asm_string = std::format("{:08x}    {:08x}", cpu.pc, insn);
  }
#endif

  switch (extract_bits(insn, 0, 2)) {
  case 0x3:
    switch (extract_bits(insn, 2, 5)) {
    // Decided at depth 1
    case 0x5:
      insn_auipc(cpu, jit, extract_rd(insn), extract_imm20(insn));
      return;
    case 0x1b:
      insn_jal(cpu, jit, extract_rd(insn), extract_jimm20(insn));
      return;
    case 0x19:
      insn_jalr(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_imm12(insn));
      return;
    case 0xd:
      insn_lui(cpu, jit, extract_rd(insn), extract_imm20(insn));
      return;
    case 0xc:
      switch (extract_bits(insn, 12, 3) | (extract_bits(insn, 25, 7) << 3)) {
      // Decided at depth 2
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
        insn_or(cpu, jit, extract_rd(insn), extract_rs1(insn),
                extract_rs2(insn));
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
    case 0x4:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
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
        // Decided at depth 3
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
    case 0x18:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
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
    case 0x1c:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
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
        // Decided at depth 3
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
    case 0x3:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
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
    case 0x0:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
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
    case 0x8:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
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
    return;
  case 0x2:
    switch (extract_bits(insn, 13, 3)) {
    // Decided at depth 1
    case 0x2:
      insn_c_lwsp(cpu, jit, extract_rd_n0(insn), extract_c_uimm8sphilo(insn));
      return;
    case 0x0:
      insn_c_slli(cpu, jit, extract_rd_rs1_n0(insn),
                  extract_c_nzuimm6hilo(insn));
      return;
    case 0x6:
      insn_c_swsp(cpu, jit, extract_c_rs2(insn), extract_c_uimm8sp_s(insn));
      return;
    case 0x4:
      if ((insn & 0xffff) == 0x9002) {
        insn_c_ebreak(cpu, jit);
        return;
      }
      if ((insn & 0xf07f) == 0x9002) {
        insn_c_jalr(cpu, jit, extract_c_rs1_n0(insn));
        return;
      }
      if ((insn & 0xf07f) == 0x8002) {
        insn_c_jr(cpu, jit, extract_rs1_n0(insn));
        return;
      }
      if ((insn & 0xf003) == 0x9002) {
        insn_c_add(cpu, jit, extract_rd_rs1_n0(insn), extract_c_rs2_n0(insn));
        return;
      }
      if ((insn & 0xf003) == 0x8002) {
        insn_c_mv(cpu, jit, extract_rd_n0(insn), extract_c_rs2_n0(insn));
        return;
      }
      switch (extract_bits(insn, 12, 1)) {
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
  case 0x1:
    if ((insn & 0xef83) == 0x1) {
      insn_c_nop(cpu, jit, extract_c_nzimm6hilo(insn));
      return;
    }
    if ((insn & 0xef83) == 0x6101) {
      insn_c_addi16sp(cpu, jit, extract_c_nzimm10hilo(insn));
      return;
    }
    if ((insn & 0xe003) == 0x1) {
      insn_c_addi(cpu, jit, extract_rd_rs1_n0(insn),
                  extract_c_nzimm6hilo(insn));
      return;
    }
    if ((insn & 0xe003) == 0x6001) {
      insn_c_lui(cpu, jit, extract_rd_n2(insn), extract_c_nzimm18hilo(insn));
      return;
    }
    switch (extract_bits(insn, 13, 3)) {
    // Decided at depth 1
    case 0x6:
      insn_c_beqz(cpu, jit, extract_rs1_p(insn), extract_c_bimm9hilo(insn));
      return;
    case 0x7:
      insn_c_bnez(cpu, jit, extract_rs1_p(insn), extract_c_bimm9hilo(insn));
      return;
    case 0x5:
      insn_c_j(cpu, jit, extract_c_imm12(insn));
      return;
    case 0x1:
      insn_c_jal(cpu, jit, extract_c_imm12(insn));
      return;
    case 0x2:
      insn_c_li(cpu, jit, extract_rd_n0(insn), extract_c_imm6hilo(insn));
      return;
    case 0x4:
      switch (extract_bits(insn, 10, 2)) {
      // Decided at depth 2
      case 0x2:
        insn_c_andi(cpu, jit, extract_rd_rs1_p(insn), extract_c_imm6hilo(insn));
        return;
      case 0x1:
        insn_c_srai(cpu, jit, extract_rd_rs1_p(insn), extract_c_nzuimm5(insn));
        return;
      case 0x0:
        insn_c_srli(cpu, jit, extract_rd_rs1_p(insn), extract_c_nzuimm5(insn));
        return;
      case 0x3:
        switch (extract_bits(insn, 5, 2) | (extract_bits(insn, 12, 1) << 2)) {
        // Decided at depth 3
        case 0x3:
          insn_c_and(cpu, jit, extract_rd_rs1_p(insn), extract_rs2_p(insn));
          return;
        case 0x2:
          insn_c_or(cpu, jit, extract_rd_rs1_p(insn), extract_rs2_p(insn));
          return;
        case 0x0:
          insn_c_sub(cpu, jit, extract_rd_rs1_p(insn), extract_rs2_p(insn));
          return;
        case 0x1:
          insn_c_xor(cpu, jit, extract_rd_rs1_p(insn), extract_rs2_p(insn));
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
    default:
      // Illegal instruction
      return;
    }
    return;
  case 0x0:
    switch (extract_bits(insn, 13, 3)) {
    // Decided at depth 1
    case 0x0:
      insn_c_addi4spn(cpu, jit, extract_rd_p(insn), extract_c_nzuimm10(insn));
      return;
    case 0x2:
      insn_c_lw(cpu, jit, extract_rd_p(insn), extract_rs1_p(insn),
                extract_c_uimm7hilo(insn));
      return;
    case 0x6:
      insn_c_sw(cpu, jit, extract_rs1_p(insn), extract_rs2_p(insn),
                extract_c_uimm7hilo(insn));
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
