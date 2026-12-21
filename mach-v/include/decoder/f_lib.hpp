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

// --- Loads and stores ---

/// flw
auto flw(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void;
/// fsw
auto fsw(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const imm12) -> void;

// --- Compressed loads and stores (C + F) ---
// Separate from flw/fsw, as the PC increment differs. uimm is zero extended.

/// c.flw
auto c_flw(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const uimm) -> void;
/// c.fsw
auto c_fsw(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const uimm)
    -> void;

// --- Arithmetic ---

/// fadd.s
auto fadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
/// fsub.s
auto fsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
/// fmul.s
auto fmul_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
/// fdiv.s
auto fdiv_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
/// fsqrt.s
auto fsqrt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm) -> void;
/// fmin.s
auto fmin_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
/// fmax.s
auto fmax_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;

// --- Fused multiply-add ---

/// fmadd.s
auto fmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void;
/// fmsub.s
auto fmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void;
/// fnmadd.s
auto fnmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void;
/// fnmsub.s
auto fnmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void;

// --- Conversion from integer ---

/// fcvt.s.w
auto fcvt_s_w(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;
/// fcvt.s.wu
auto fcvt_s_wu(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;

// --- Conversion to integer ---

/// fcvt.w.s
auto fcvt_w_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;
/// fcvt.wu.s
auto fcvt_wu_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;

// --- Sign injection ---

/// fsgnj.s
auto fsgnj_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void;
/// fsgnjn.s
auto fsgnjn_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void;
/// fsgnjx.s
auto fsgnjx_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void;

// --- Moves between x and f registers ---

/// fmv.w.x
auto fmv_w_x(CPU *cpu, reg_t const rd, reg_t const rs1) -> void;
/// fmv.x.w
auto fmv_x_w(CPU *cpu, reg_t const rd, reg_t const rs1) -> void;

// --- Comparison and classification ---

/// feq.s
auto feq_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
/// flt.s
auto flt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
/// fle.s
auto fle_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
/// fclass.s
auto fclass_s(CPU *cpu, reg_t const rd, reg_t const rs1) -> void;

// NOLINTEND(readability-avoid-const-params-in-decls)
