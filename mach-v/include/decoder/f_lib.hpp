/**
 * @file
 * @author Daniel Schloms
 * @brief Inner implementations of the RISC-V F extension instructions.
 *
 * insn_* call them directly and translated code through a function pointer
 * (GCCJIT::translate_call()). They don't update the PC.
 */

#pragma once

#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <jit/translator.hpp>

/// Whether @a csr is fflags, frm or fcsr, views of one register that are
/// accessed through csr_float()
constexpr auto is_float_csr(reg_t const csr) -> bool {
  return csr == fflags || csr == frm || csr == fcsr;
}

/// Execute a Zicsr instruction on a floating-point CSR
auto insn_csr_float(CPU &cpu, Translator &jit, reg_t rd, reg_t src, reg_t csr,
                    reg_t op) -> void;

// NOLINTBEGIN(readability-avoid-const-params-in-decls)

/// Zicsr access to fflags, frm or fcsr. @a src is a register index, or the
/// immediate if @a op has csr_op_imm set.
auto csr_float(CPU *cpu, reg_t const rd, reg_t const src, reg_t const csr,
               reg_t const op) -> void;

/// csr_float() for compiled code, which must not run with a reserved frm
/// (GCCJIT::require_legal_frm()). False, without an effect: frm would be
/// reserved, the interpreter has to execute the instruction.
auto csr_float_compiled(CPU *cpu, reg_t const rd, reg_t const src,
                        reg_t const csr, reg_t const op) -> bool;

// NOLINTEND(readability-avoid-const-params-in-decls)
