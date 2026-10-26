// AUTO-GENERATED 2026-10-26 22:19:04.778870+00:00
// Extensions {'rv32_c', 'rv_c'}

#pragma once

#include <cpu/cpu.hpp>
#include <architecture/riscv.hpp>
#include <jit/jit.hpp>

// Extension: rv32_c

auto insn_c_jal (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_imm12) -> void;
auto insn_c_slli (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_n0, reg_t const c_nzuimm6) -> void;
auto insn_c_srai (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p, reg_t const c_nzuimm5) -> void;
auto insn_c_srli (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p, reg_t const c_nzuimm5) -> void;

// Extension: rv_c

auto insn_c_add (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_n0, reg_t const c_rs2_n0) -> void;
auto insn_c_addi (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_n0, reg_t const c_nzimm6) -> void;
auto insn_c_addi16sp (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_nzimm10) -> void;
auto insn_c_addi4spn (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_p, reg_t const c_nzuimm10) -> void;
auto insn_c_and (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p, reg_t const rs2_p) -> void;
auto insn_c_andi (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p, reg_t const c_imm6) -> void;
auto insn_c_beqz (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_p, reg_t const c_bimm9) -> void;
auto insn_c_bnez (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_p, reg_t const c_bimm9) -> void;
auto insn_c_ebreak (CPU &cpu, [[maybe_unused]] JIT &jit) -> void;
auto insn_c_j (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_imm12) -> void;
auto insn_c_jalr (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_rs1_n0) -> void;
auto insn_c_jr (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_n0) -> void;
auto insn_c_li (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n0, reg_t const c_imm6) -> void;
auto insn_c_lui (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n2, reg_t const c_nzimm18) -> void;
auto insn_c_lw (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_p, reg_t const rs1_p, reg_t const c_uimm7) -> void;
auto insn_c_lwsp (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n0, reg_t const c_uimm8sp) -> void;
auto insn_c_mv (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_n0, reg_t const c_rs2_n0) -> void;
auto insn_c_nop (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_nzimm6) -> void;
auto insn_c_or (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p, reg_t const rs2_p) -> void;
auto insn_c_sub (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p, reg_t const rs2_p) -> void;
auto insn_c_sw (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1_p, reg_t const rs2_p, reg_t const c_uimm7) -> void;
auto insn_c_swsp (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const c_rs2, reg_t const c_uimm8sp_s) -> void;
auto insn_c_xor (CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd_rs1_p, reg_t const rs2_p) -> void;
