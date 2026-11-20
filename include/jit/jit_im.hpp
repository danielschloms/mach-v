/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides an API for relevant JIT translation functions for
 * the RISC-V "I" base instruction set, as well as the "M" extension.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <jit/jit.hpp>
#include <libgccjit.h>

auto translate_nop(JIT &jit, CPU &cpu, reg_t pc_increment) -> void;

auto translate_binary(JIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                   gcc_jit_binary_op op, bool arith_shift, reg_t pc_increment)
    -> void;

auto translate_binary_imm(JIT &jit, CPU &cpu, uint32_t rs1, uint32_t imm,
                       uint32_t rd, gcc_jit_binary_op op, bool arith_shift,
                       reg_t pc_increment) -> void;

auto translate_binary_cmp(JIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2,
                       uint32_t rd, gcc_jit_comparison cmp_op, bool is_signed,
                       reg_t pc_increment) -> void;

auto translate_binary_imm_cmp(JIT &jit, CPU &cpu, uint32_t rs1, uint32_t imm,
                           uint32_t rd, gcc_jit_comparison cmp_op,
                           bool is_signed, reg_t pc_increment) -> void;

auto translate_assign(JIT &jit, CPU &cpu, uint32_t rd, uint32_t value,
                           reg_t pc_increment) -> void;

auto translate_load(JIT &jit, CPU &cpu, uint32_t rd, uint32_t rs1, uint32_t offset,
              size_t n_bytes, reg_t pc_increment, bool is_signed) -> void;

auto translate_store(JIT &jit, CPU &cpu, uint32_t rs2, uint32_t rs1, uint32_t offset,
               size_t n_bytes, reg_t pc_increment) -> void;

auto translate_branch(JIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2,
                   reg_t taken_offset, reg_t not_taken_offset,
                   gcc_jit_comparison cmp_op, bool signed_op,
                   bool initial_taken) -> void;

auto translate_jal(JIT &jit, CPU &cpu, uint32_t rd, reg_t simm, reg_t pc_increment)
    -> void;

auto translate_jalr(JIT &jit, CPU &cpu, uint32_t rd, uint32_t rs1, reg_t simm,
                 reg_t pc_increment) -> void;

auto translate_div(JIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                gcc_jit_binary_op op, bool is_signed) -> void;

auto translate_mulh(JIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                 bool signed_rs1, bool signed_rs2) -> void;

auto translate_ecall(JIT &jit, CPU &cpu, uint32_t xtvec_csr,
                      uint32_t xcause_csr, reg_t code) -> void;

auto translate_csr_jump(JIT &jit, CPU &cpu, uint32_t csr) -> void;