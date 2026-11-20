/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides an API for relevant JIT translation functions for
 * the RISC-V "Zicsr" base instruction set.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <jit/jit.hpp>
#include <libgccjit.h>

auto translate_csrrw(JIT &jit, CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd)
    -> void;

auto translate_csrrs(JIT &jit, CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd)
    -> void;

auto translate_csrrc(JIT &jit, CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd)
    -> void;

auto translate_csrrwi(JIT &jit, CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void;

auto translate_csrrsi(JIT &jit, CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void;

auto translate_csrrci(JIT &jit, CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void;