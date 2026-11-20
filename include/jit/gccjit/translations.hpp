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
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>

// I, M

auto translate_nop(gccjit::GCCJIT &jit, CPU &cpu, reg_t pc_increment) -> void;

auto translate_binary(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                   gcc_jit_binary_op op, bool arith_shift, reg_t pc_increment)
    -> void;

auto translate_binary_imm(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t imm,
                       uint32_t rd, gcc_jit_binary_op op, bool arith_shift,
                       reg_t pc_increment) -> void;

auto translate_binary_cmp(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2,
                       uint32_t rd, gcc_jit_comparison cmp_op, bool is_signed,
                       reg_t pc_increment) -> void;

auto translate_binary_imm_cmp(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t imm,
                           uint32_t rd, gcc_jit_comparison cmp_op,
                           bool is_signed, reg_t pc_increment) -> void;

auto translate_assign(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rd, uint32_t value,
                           reg_t pc_increment) -> void;

auto translate_load(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rd, uint32_t rs1, uint32_t offset,
              size_t n_bytes, reg_t pc_increment, bool is_signed) -> void;

auto translate_store(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs2, uint32_t rs1, uint32_t offset,
               size_t n_bytes, reg_t pc_increment) -> void;

auto translate_branch(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2,
                   reg_t taken_offset, reg_t not_taken_offset,
                   gcc_jit_comparison cmp_op, bool signed_op,
                   bool initial_taken) -> void;

auto translate_jal(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rd, reg_t simm, reg_t pc_increment)
    -> void;

auto translate_jalr(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rd, uint32_t rs1, reg_t simm,
                 reg_t pc_increment) -> void;

auto translate_div(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                gcc_jit_binary_op op, bool is_signed) -> void;

auto translate_mulh(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                 bool signed_rs1, bool signed_rs2) -> void;

auto translate_ecall(gccjit::GCCJIT &jit, CPU &cpu, uint32_t xtvec_csr,
                      uint32_t xcause_csr, reg_t code) -> void;

auto translate_csr_jump(gccjit::GCCJIT &jit, CPU &cpu, uint32_t csr) -> void;

// Zicsr

auto translate_csrrw(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, reg_t csr,
                     uint32_t rd) -> void;

auto translate_csrrs(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, reg_t csr,
                     uint32_t rd) -> void;

auto translate_csrrc(gccjit::GCCJIT &jit, CPU &cpu, uint32_t rs1, reg_t csr,
                     uint32_t rd) -> void;

auto translate_csrrwi(gccjit::GCCJIT &jit, CPU &cpu, reg_t imm, reg_t csr,
                      uint32_t rd) -> void;

auto translate_csrrsi(gccjit::GCCJIT &jit, CPU &cpu, reg_t imm, reg_t csr,
                      uint32_t rd) -> void;

auto translate_csrrci(gccjit::GCCJIT &jit, CPU &cpu, reg_t imm, reg_t csr,
                      uint32_t rd) -> void;