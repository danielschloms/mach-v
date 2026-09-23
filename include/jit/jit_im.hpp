/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides an API for relevant JIT translation functions for
 * the RISC-V "I" base instruction set, as well as the "M" extension.
 */

#pragma once

#include <architecture/architecture.hpp>
#include <architecture/riscv.hpp>
#include <cstdint>
#include <jit/jit.hpp>
#include <libgccjit.h>

auto jit_nop(JIT &jit, CPU &cpu, reg_t const pc_increment) -> void;

auto jit_binary_op(JIT &jit, CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                   uint32_t const rd, gcc_jit_binary_op const op,
                   bool const arith_shift, reg_t const pc_increment) -> void;

auto jit_imm_binary_op(JIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const imm, uint32_t const rd,
                       gcc_jit_binary_op const op, bool const arith_shift,
                       reg_t const pc_increment) -> void;

auto jit_binary_cmp_op(JIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const rs2, uint32_t const rd,
                       gcc_jit_comparison const cmp_op, bool const is_signed,
                       reg_t const pc_increment) -> void;

auto jit_imm_binary_cmp_op(JIT &jit, CPU &cpu, uint32_t const rs1,
                           uint32_t const imm, uint32_t const rd,
                           gcc_jit_comparison const cmp_op,
                           bool const is_signed,
                           reg_t const pc_increment) -> void;

auto jit_static_assignment(JIT &jit, CPU &cpu, uint32_t const rd,
                           uint32_t const value,
                           reg_t const pc_increment) -> void;

auto jit_load(JIT &jit, CPU &cpu, uint32_t const rd, uint32_t const rs1,
              uint32_t const offset, size_t const n_bytes,
              reg_t const pc_increment, bool const is_signed) -> void;

auto jit_store(JIT &jit, CPU &cpu, uint32_t const rs2, uint32_t const rs1,
               uint32_t const offset, size_t const n_bytes,
               reg_t const pc_increment) -> void;

auto jit_branch_op(JIT &jit, CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                   reg_t taken_offset, reg_t not_taken_offset,
                   gcc_jit_comparison const cmp_op,
                   bool const signed_op) -> void;

auto jit_jal_op(JIT &jit, CPU &cpu, uint32_t const rd, reg_t const simm,
                reg_t const pc_increment) -> void;

auto jit_jalr_op(JIT &jit, CPU &cpu, uint32_t const rd, uint32_t const rs1,
                 reg_t const simm, reg_t const pc_increment) -> void;

auto jit_div_op(JIT &jit, CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                uint32_t const rd, gcc_jit_binary_op const op,
                bool const is_signed) -> void;

auto jit_mulh_op(JIT &jit, CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                 uint32_t const rd, bool const signed_rs1,
                 bool const signed_rs2) -> void;

auto jit_exception_op(JIT &jit, CPU &cpu, uint32_t const xtvec_csr,
                      uint32_t const xcause_csr, reg_t const code) -> void;

auto jit_jump_csr_op(JIT &jit, CPU &cpu, uint32_t const csr) -> void;