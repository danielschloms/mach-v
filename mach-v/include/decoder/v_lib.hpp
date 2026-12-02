/**
 * @file
 * @author Daniel Schloms
 * @brief Parts of the RISC-V V extension that other extensions need.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>

namespace gccjit {
class GCCJIT;
} // namespace gccjit

/**
 * @brief Whether the CSR is one of the fixed-point CSRs (vxsat, vxrm, vcsr),
 * which are views of the same state and must be accessed via
 * insn_csr_vector.
 */
constexpr auto is_vector_csr(reg_t const csr) -> bool {
  return csr == vxsat || csr == vxrm || csr == vcsr;
}

/**
 * @brief Execute a Zicsr instruction on a fixed-point vector CSR. op as for
 * insn_csr_float (see f_lib.hpp).
 */
auto insn_csr_vector(CPU &cpu, gccjit::GCCJIT &jit, reg_t rd, reg_t src,
                     reg_t csr, reg_t op) -> void;
