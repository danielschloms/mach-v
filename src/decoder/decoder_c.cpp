// AUTO-GENERATED 2026-10-26 22:31:31.060092+00:00
// Extensions {'rv32_c', 'rv_c'}

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/decoder_compressed.hpp>
#include <decoder/decoder_util_v2.hpp>
#include <decoder/instructions_c.hpp>
#include <jit/jit.hpp>
#include <jit/jit_im.hpp>
#include <jit/jit_zicsr.hpp>
#include <utility/utility.hpp>

auto decode_compressed(CPU &cpu, JIT &jit, Instruction const insn) -> void {
  if ((insn & 0xef83) == 0x1) {
    insn_c_nop(cpu, jit, extract_c_nzimm6hilo(insn));
    return;
  }
  if ((insn & 0xef83) == 0x6101) {
    insn_c_addi16sp(cpu, jit, extract_c_nzimm10hilo(insn));
    return;
  }
  if ((insn & 0xe003) == 0x1) {
    insn_c_addi(cpu, jit, extract_rd_rs1_n0(insn), extract_c_nzimm6hilo(insn));
    return;
  }
  if ((insn & 0xe003) == 0x6001) {
    insn_c_lui(cpu, jit, extract_rd_n2(insn), extract_c_nzimm18hilo(insn));
    return;
  }
  switch (extract_bits(insn, 0, 2) | (extract_bits(insn, 13, 3) << 2)) {
  // Decided at depth 0
  case 0x0:
    insn_c_addi4spn(cpu, jit, extract_rd_p(insn), extract_c_nzuimm10(insn));
    return;
  case 0x19:
    insn_c_beqz(cpu, jit, extract_rs1_p(insn), extract_c_bimm9hilo(insn));
    return;
  case 0x1d:
    insn_c_bnez(cpu, jit, extract_rs1_p(insn), extract_c_bimm9hilo(insn));
    return;
  case 0x15:
    insn_c_j(cpu, jit, extract_c_imm12(insn));
    return;
  case 0x5:
    insn_c_jal(cpu, jit, extract_c_imm12(insn));
    return;
  case 0x9:
    insn_c_li(cpu, jit, extract_rd_n0(insn), extract_c_imm6hilo(insn));
    return;
  case 0x8:
    insn_c_lw(cpu, jit, extract_rd_p(insn), extract_rs1_p(insn),
              extract_c_uimm7hilo(insn));
    return;
  case 0xa:
    insn_c_lwsp(cpu, jit, extract_rd_n0(insn), extract_c_uimm8sphilo(insn));
    return;
  case 0x2:
    insn_c_slli(cpu, jit, extract_rd_rs1_n0(insn), extract_c_nzuimm6hilo(insn));
    return;
  case 0x18:
    insn_c_sw(cpu, jit, extract_rs1_p(insn), extract_rs2_p(insn),
              extract_c_uimm7hilo(insn));
    return;
  case 0x1a:
    insn_c_swsp(cpu, jit, extract_c_rs2(insn), extract_c_uimm8sp_s(insn));
    return;
  case 0x12:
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
  case 0x11:
    switch (extract_bits(insn, 10, 2)) {
    // Decided at depth 1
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
      // Decided at depth 2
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
}
