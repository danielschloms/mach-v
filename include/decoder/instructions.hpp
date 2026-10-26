// AUTO-GENERATED 2026-10-26 19:46:43.671423+00:00
// Extensions {'rv_system', 'rv_zifencei', 'rv_zicsr', 'rv_i', 'rv32_i', 'rv_f', 'rv_m'}

#pragma once

#include <cpu/cpu.hpp>
#include <architecture/riscv.hpp>
#include <jit/jit.hpp>

// Extension: rv32_i

auto insn_slli (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const shamtw) -> void;
auto insn_srai (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const shamtw) -> void;
auto insn_srli (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const shamtw) -> void;

// Extension: rv_f

auto insn_fadd_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2, reg_t const rm) -> void;
auto insn_fclass_s (CPU *cpu, reg_t const rd, reg_t const rs1) -> void;
auto insn_fcvt_s_w (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm) -> void;
auto insn_fcvt_s_wu (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm) -> void;
auto insn_fcvt_w_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm) -> void;
auto insn_fcvt_wu_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm) -> void;
auto insn_fdiv_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2, reg_t const rm) -> void;
auto insn_feq_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_fle_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_flt_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_flw (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_fmadd_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2, reg_t const rs3, reg_t const rm) -> void;
auto insn_fmax_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_fmin_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_fmsub_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2, reg_t const rs3, reg_t const rm) -> void;
auto insn_fmul_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2, reg_t const rm) -> void;
auto insn_fmv_w_x (CPU *cpu, reg_t const rd, reg_t const rs1) -> void;
auto insn_fmv_x_w (CPU *cpu, reg_t const rd, reg_t const rs1) -> void;
auto insn_fnmadd_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2, reg_t const rs3, reg_t const rm) -> void;
auto insn_fnmsub_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2, reg_t const rs3, reg_t const rm) -> void;
auto insn_fsgnj_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_fsgnjn_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_fsgnjx_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_fsqrt_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm) -> void;
auto insn_fsub_s (CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2, reg_t const rm) -> void;
auto insn_fsw (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const imm12) -> void;

// Extension: rv_i

auto insn_add (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_addi (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_and (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_andi (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_auipc (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const imm20) -> void;
auto insn_beq (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const bimm12) -> void;
auto insn_bge (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const bimm12) -> void;
auto insn_bgeu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const bimm12) -> void;
auto insn_blt (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const bimm12) -> void;
auto insn_bltu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const bimm12) -> void;
auto insn_bne (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const bimm12) -> void;
auto insn_ebreak (CPU &cpu, [[maybe_unused]] JIT &jit) -> void;
auto insn_ecall (CPU &cpu, [[maybe_unused]] JIT &jit) -> void;
auto insn_fence (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const fm, reg_t const pred, reg_t const succ, reg_t const rs1, reg_t const rd) -> void;
auto insn_jal (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const jimm20) -> void;
auto insn_jalr (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_lb (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_lbu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_lh (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_lhu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_lui (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const imm20) -> void;
auto insn_lw (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_or (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_ori (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_sb (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const imm12) -> void;
auto insn_sh (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const imm12) -> void;
auto insn_sll (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_slt (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_slti (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_sltiu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto insn_sltu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_sra (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_srl (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_sub (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_sw (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1, reg_t const rs2, reg_t const imm12) -> void;
auto insn_xor (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_xori (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;

// Extension: rv_m

auto insn_div (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_divu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_mul (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_mulh (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_mulhsu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_mulhu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_rem (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto insn_remu (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;

// Extension: rv_system

auto insn_mret (CPU &cpu, [[maybe_unused]] JIT &jit) -> void;
auto insn_wfi (CPU &cpu, [[maybe_unused]] JIT &jit) -> void;

// Extension: rv_zicsr

auto insn_csrrc (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const csr) -> void;
auto insn_csrrci (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const csr, reg_t const zimm5) -> void;
auto insn_csrrs (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const csr) -> void;
auto insn_csrrsi (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const csr, reg_t const zimm5) -> void;
auto insn_csrrw (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const rs1, reg_t const csr) -> void;
auto insn_csrrwi (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd, reg_t const csr, reg_t const zimm5) -> void;

// Extension: rv_zifencei

auto insn_fence_i (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const imm12, reg_t const rs1, reg_t const rd) -> void;
