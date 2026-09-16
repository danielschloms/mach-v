/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides an API for relevant JIT translation functions for
 * the RISC-V "Zicsr" base instruction set.
 */

#pragma once

#include <architecture/architecture.hpp>
#include <architecture/riscv.hpp>
#include <cstdint>
#include <jit/jit.hpp>
#include <libgccjit.h>

auto jit_csrrw(JIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
               uint32_t const rd) -> void;

auto jit_csrrs(JIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
               uint32_t const rd) -> void;

auto jit_csrrc(JIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
               uint32_t const rd) -> void;

auto jit_csrrwi(JIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                uint32_t const rd) -> void;

auto jit_csrrsi(JIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                uint32_t const rd) -> void;

auto jit_csrrci(JIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                uint32_t const rd) -> void;