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

namespace gccjit {

// I, M

auto translate_nop(GCCJIT &jit, CPU &cpu, reg_t pc_increment) -> void;

auto translate_binary(GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2,
                      uint32_t rd, gcc_jit_binary_op op, bool arith_shift,
                      reg_t pc_increment) -> void;

auto translate_binary_imm(GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t imm,
                          uint32_t rd, gcc_jit_binary_op op, bool arith_shift,
                          reg_t pc_increment) -> void;

auto translate_binary_cmp(GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2,
                          uint32_t rd, gcc_jit_comparison cmp_op,
                          bool is_signed, reg_t pc_increment) -> void;

auto translate_binary_imm_cmp(GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t imm,
                              uint32_t rd, gcc_jit_comparison cmp_op,
                              bool is_signed, reg_t pc_increment) -> void;

auto translate_assign(GCCJIT &jit, CPU &cpu, uint32_t rd, uint32_t value,
                      reg_t pc_increment) -> void;

auto translate_load(GCCJIT &jit, CPU &cpu, uint32_t rd, uint32_t rs1,
                    uint32_t offset, size_t n_bytes, reg_t pc_increment,
                    bool is_signed) -> void;

auto translate_store(GCCJIT &jit, CPU &cpu, uint32_t rs2, uint32_t rs1,
                     uint32_t offset, size_t n_bytes, reg_t pc_increment)
    -> void;

auto translate_branch(GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2,
                      reg_t taken_offset, reg_t not_taken_offset,
                      gcc_jit_comparison cmp_op, bool signed_op,
                      bool initial_taken) -> void;

auto translate_jal(GCCJIT &jit, CPU &cpu, uint32_t rd, reg_t simm,
                   reg_t pc_increment) -> void;

auto translate_jalr(GCCJIT &jit, CPU &cpu, uint32_t rd, uint32_t rs1,
                    reg_t simm, reg_t pc_increment) -> void;

auto translate_div(GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2,
                   uint32_t rd, gcc_jit_binary_op op, bool is_signed) -> void;

auto translate_mulh(GCCJIT &jit, CPU &cpu, uint32_t rs1, uint32_t rs2,
                    uint32_t rd, bool signed_rs1, bool signed_rs2) -> void;

auto translate_ecall(GCCJIT &jit, CPU &cpu, uint32_t xtvec_csr,
                     uint32_t xcause_csr, reg_t code) -> void;

auto translate_csr_jump(GCCJIT &jit, CPU &cpu, uint32_t csr) -> void;

// Zicsr

auto translate_csrrw(GCCJIT &jit, CPU &cpu, uint32_t rs1, reg_t csr,
                     uint32_t rd) -> void;

auto translate_csrrs(GCCJIT &jit, CPU &cpu, uint32_t rs1, reg_t csr,
                     uint32_t rd) -> void;

auto translate_csrrc(GCCJIT &jit, CPU &cpu, uint32_t rs1, reg_t csr,
                     uint32_t rd) -> void;

auto translate_csrrwi(GCCJIT &jit, CPU &cpu, reg_t imm, reg_t csr, uint32_t rd)
    -> void;

auto translate_csrrsi(GCCJIT &jit, CPU &cpu, reg_t imm, reg_t csr, uint32_t rd)
    -> void;

auto translate_csrrci(GCCJIT &jit, CPU &cpu, reg_t imm, reg_t csr, uint32_t rd)
    -> void;

} // namespace gccjit