/**
 * @file
 * @author Daniel Schloms
 * @brief Inner implementations of the RISC-V F extension instructions.
 *
 * These are shared by the interpreter and the JIT: insn_* call them directly,
 * translated code calls them through gccjit::WrappedInstruction (see
 * jit/jitlib_f.hpp). They are extern "C", so the JIT can import them by their
 * unmangled name. They don't update the PC, as the PC is handled by the caller
 * (insn_* or the translated code).
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>

namespace gccjit {
class GCCJIT;
} // namespace gccjit

// Operations of csr_float, bits 0-1
inline constexpr reg_t csr_op_rw = 0;
inline constexpr reg_t csr_op_rs = 1;
inline constexpr reg_t csr_op_rc = 2;
// Set if the source is an immediate (zimm5) instead of a register index
inline constexpr reg_t csr_op_imm = 4;

/**
 * @brief Whether the CSR is a floating-point CSR (fflags, frm, fcsr), which
 * are views of the same register and must be accessed via csr_float.
 */
constexpr auto is_float_csr(reg_t const csr) -> bool {
  return csr == fflags || csr == frm || csr == fcsr;
}

/**
 * @brief Execute a Zicsr instruction on a floating-point CSR.
 */
auto insn_csr_float(CPU &cpu, gccjit::GCCJIT &jit, reg_t rd, reg_t src,
                    reg_t csr, reg_t op) -> void;

extern "C" {

// NOLINTBEGIN(readability-avoid-const-params-in-decls)

// Zicsr access to fflags, frm, fcsr. src is a register index, or the
// immediate if op has csr_op_imm set
auto csr_float(CPU *cpu, reg_t const rd, reg_t const src, reg_t const csr,
               reg_t const op) -> void;

// Loads & stores
auto flw(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
auto fsw(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const imm12) -> void;
// Compressed loads & stores (C + F). Same as flw/fsw, but separate functions
// for the JIT, as the PC increment differs. uimm is zero extended.
auto c_flw(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const uimm) -> void;
auto c_fsw(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const uimm)
    -> void;

// Arithmetic
auto fadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
auto fsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
auto fmul_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
auto fdiv_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
auto fsqrt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm) -> void;
auto fmin_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto fmax_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;

// Fused multiply-add
auto fmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void;
auto fmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void;
auto fnmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void;
auto fnmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void;

// Conversion: int -> f
auto fcvt_s_w(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;
auto fcvt_s_wu(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;
// Conversion: f -> int
auto fcvt_w_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;
auto fcvt_wu_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;

// Sign injection
auto fsgnj_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void;
auto fsgnjn_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void;
auto fsgnjx_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void;

// Moves: reg -> freg, freg -> reg
auto fmv_w_x(CPU *cpu, reg_t const rd, reg_t const rs1) -> void;
auto fmv_x_w(CPU *cpu, reg_t const rd, reg_t const rs1) -> void;

// Comparison & classification
auto feq_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto flt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto fle_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto fclass_s(CPU *cpu, reg_t const rd, reg_t const rs1) -> void;

// NOLINTEND(readability-avoid-const-params-in-decls)

} // extern "C"
