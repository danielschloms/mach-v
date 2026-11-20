// AUTO-GENERATED 2026-10-28 13:47:21.787307+00:00
// Extensions {'rv_zifencei', 'rv_zicsr', 'rv32_i', 'rv32_c', 'rv_system',
// 'rv_m', 'rv_c', 'rv_i'}

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <jit/gccjit/gccjit.hpp>

// Extension: rv32_c

auto insn_c_jal(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t c_imm12)
    -> void;
auto insn_c_slli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 reg_t rd_rs1_n0, reg_t c_nzuimm6) -> void;
auto insn_c_srai(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_rs1_p,
                 reg_t c_nzuimm5) -> void;
auto insn_c_srli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_rs1_p,
                 reg_t c_nzuimm5) -> void;

// Extension: rv32_i

auto insn_slli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t shamtw) -> void;
auto insn_srai(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t shamtw) -> void;
auto insn_srli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t shamtw) -> void;

// Extension: rv_c

auto insn_c_add(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_rs1_n0,
                reg_t c_rs2_n0) -> void;
auto insn_c_addi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 reg_t rd_rs1_n0, reg_t c_nzimm6) -> void;
auto insn_c_addi16sp(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                     reg_t c_nzimm10) -> void;
auto insn_c_addi4spn(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_p,
                     reg_t c_nzuimm10) -> void;
auto insn_c_and(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_rs1_p,
                reg_t rs2_p) -> void;
auto insn_c_andi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_rs1_p,
                 reg_t c_imm6) -> void;
auto insn_c_beqz(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1_p,
                 reg_t c_bimm9) -> void;
auto insn_c_bnez(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1_p,
                 reg_t c_bimm9) -> void;
auto insn_c_ebreak(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void;
auto insn_c_j(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t c_imm12)
    -> void;
auto insn_c_jalr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t c_rs1_n0)
    -> void;
auto insn_c_jr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1_n0)
    -> void;
auto insn_c_li(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_n0,
               reg_t c_imm6) -> void;
auto insn_c_lui(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_n2,
                reg_t c_nzimm18) -> void;
auto insn_c_lw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_p,
               reg_t rs1_p, reg_t c_uimm7) -> void;
auto insn_c_lwsp(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_n0,
                 reg_t c_uimm8sp) -> void;
auto insn_c_mv(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_n0,
               reg_t c_rs2_n0) -> void;
auto insn_c_nop(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t c_nzimm6)
    -> void;
auto insn_c_or(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_rs1_p,
               reg_t rs2_p) -> void;
auto insn_c_sub(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_rs1_p,
                reg_t rs2_p) -> void;
auto insn_c_sw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1_p,
               reg_t rs2_p, reg_t c_uimm7) -> void;
auto insn_c_swsp(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t c_rs2,
                 reg_t c_uimm8sp_s) -> void;
auto insn_c_xor(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd_rs1_p,
                reg_t rs2_p) -> void;

// Extension: rv_i

auto insn_add(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_addi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t imm12) -> void;
auto insn_and(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_andi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t imm12) -> void;
auto insn_auipc(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                reg_t imm20) -> void;
auto insn_beq(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1,
              reg_t rs2, reg_t bimm12) -> void;
auto insn_bge(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1,
              reg_t rs2, reg_t bimm12) -> void;
auto insn_bgeu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1,
               reg_t rs2, reg_t bimm12) -> void;
auto insn_blt(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1,
              reg_t rs2, reg_t bimm12) -> void;
auto insn_bltu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1,
               reg_t rs2, reg_t bimm12) -> void;
auto insn_bne(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1,
              reg_t rs2, reg_t bimm12) -> void;
auto insn_ebreak(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void;
auto insn_ecall(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void;
auto insn_fence(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t fm,
                reg_t pred, reg_t succ, reg_t rs1, reg_t rd) -> void;
auto insn_jal(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t jimm20) -> void;
auto insn_jalr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t imm12) -> void;
auto insn_lb(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
             reg_t rs1, reg_t imm12) -> void;
auto insn_lbu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t imm12) -> void;
auto insn_lh(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
             reg_t rs1, reg_t imm12) -> void;
auto insn_lhu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t imm12) -> void;
auto insn_lui(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t imm20) -> void;
auto insn_lw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
             reg_t rs1, reg_t imm12) -> void;
auto insn_or(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
             reg_t rs1, reg_t rs2) -> void;
auto insn_ori(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t imm12) -> void;
auto insn_sb(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1,
             reg_t rs2, reg_t imm12) -> void;
auto insn_sh(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1,
             reg_t rs2, reg_t imm12) -> void;
auto insn_sll(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_slt(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_slti(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t imm12) -> void;
auto insn_sltiu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                reg_t rs1, reg_t imm12) -> void;
auto insn_sltu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t rs2) -> void;
auto insn_sra(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_srl(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_sub(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_sw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rs1,
             reg_t rs2, reg_t imm12) -> void;
auto insn_xor(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_xori(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t imm12) -> void;

// Extension: rv_m

auto insn_div(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_divu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t rs2) -> void;
auto insn_mul(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_mulh(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t rs2) -> void;
auto insn_mulhsu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                 reg_t rs1, reg_t rs2) -> void;
auto insn_mulhu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                reg_t rs1, reg_t rs2) -> void;
auto insn_rem(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
              reg_t rs1, reg_t rs2) -> void;
auto insn_remu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
               reg_t rs1, reg_t rs2) -> void;

// Extension: rv_system

auto insn_mret(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void;
auto insn_wfi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit) -> void;

// Extension: rv_zicsr

auto insn_csrrc(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                reg_t rs1, reg_t csr) -> void;
auto insn_csrrci(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                 reg_t csr, reg_t zimm5) -> void;
auto insn_csrrs(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                reg_t rs1, reg_t csr) -> void;
auto insn_csrrsi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                 reg_t csr, reg_t zimm5) -> void;
auto insn_csrrw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                reg_t rs1, reg_t csr) -> void;
auto insn_csrrwi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t rd,
                 reg_t csr, reg_t zimm5) -> void;

// Extension: rv_zifencei

auto insn_fence_i(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t imm12,
                  reg_t rs1, reg_t rd) -> void;
