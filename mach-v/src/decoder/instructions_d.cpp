/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V D extension (and its compressed
 * loads and stores; with XLEN 64 also RV64D).
 *
 * As in the F extension, each instruction is implemented once, in the inner
 * functions below: insn_* execute it directly and, in DBT mode, translate it
 * into a call of the same function (GCCJIT::translate_call()).
 *
 * The float registers are 64 bits wide (FLEN 64). Single-precision values in
 * them are NaN-boxed, see CPU::read_freg_f32().
 */

extern "C" {
#include "softfloat.h"
#include "softfloat_patches.h"
}
#include "host_float.hpp"
#include "instructions_float_common.hpp"
#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <decoder/instructions.hpp>
#include <functional>
#include <jit/translator.hpp>
#include <machine/config.hpp>
#include <mmu/mmu.hpp>
#include <utility/utility.hpp>
#ifdef PRINT_ASM
#include <format>
#endif

static_assert(machine::flen == 64, "D needs FLEN 64");

// --- Inner D instructions, used in interpreted & JIT mode ---

namespace {

using namespace fpu; // NOLINT(google-build-using-namespace): helpers of F and D

constexpr uint64_t f64_sign_mask = 0x8000000000000000U;
constexpr uint32_t double_bytes = 8;

auto negate(float64_t const value) -> float64_t {
  return float64_t{.v = value.v ^ f64_sign_mask};
}

// Loads & stores. The compressed forms have the same functions, but the JIT
// needs separate ones, as the PC increment differs. uimm is zero extended.

auto load_f64(CPU *cpu, reg_t const rd, reg_t const address) -> void {
  uint64_t value = 0;
  if (MMU::mmu_read(address, &value, double_bytes)) {
    cpu->write_freg_f64(rd, float64_t{.v = value});
  }
}

auto store_f64(CPU *cpu, reg_t const rs2, reg_t const address) -> void {
  auto const value = cpu->read_freg_f64(rs2).v;
  MMU::mmu_write(address, &value, double_bytes);
}

auto fld(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void {
  load_f64(cpu, rd, cpu->read_reg(rs1) + sign_extend(imm12, 12));
}

auto fsd(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const imm12)
    -> void {
  store_f64(cpu, rs2, cpu->read_reg(rs1) + sign_extend(imm12, 12));
}

auto c_fld(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const uimm)
    -> void {
  load_f64(cpu, rd, cpu->read_reg(rs1) + uimm);
}

auto c_fsd(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const uimm)
    -> void {
  store_f64(cpu, rs2, cpu->read_reg(rs1) + uimm);
}

// Arithmetic

template <float64_t (*Op)(float64_t, float64_t)>
auto arith_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f64(rd, Op(cpu->read_freg_f64(rs1), cpu->read_freg_f64(rs2)));
  accrue_flags(cpu);
}

template <float64_t (*Op)(float64_t, float64_t), typename HostOp>
auto host_arith_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
                  reg_t const rm) -> void {
  cpu->write_freg_f64(rd, compute<Op, HostOp>(cpu, rm, cpu->read_freg_f64(rs1),
                                              cpu->read_freg_f64(rs2)));
}

auto fsqrt_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f64(rd, f64_sqrt(cpu->read_freg_f64(rs1)));
  accrue_flags(cpu);
}

// rs1 * rs2 + rs3, with the product and/or the addend negated. Negating an
// operand is exact, and the result is computed with a single rounding, so
// (-a) * b + (-c) is -(a * b) - c exactly. NaN results are canonical anyway.
template <bool NegateProduct, bool NegateAddend>
auto fma_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
           reg_t const rs3, reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  auto factor = cpu->read_freg_f64(rs1);
  auto addend = cpu->read_freg_f64(rs3);
  if constexpr (NegateProduct) {
    factor = negate(factor);
  }
  if constexpr (NegateAddend) {
    addend = negate(addend);
  }
  cpu->write_freg_f64(rd, f64_mulAdd(factor, cpu->read_freg_f64(rs2), addend));
  accrue_flags(cpu);
}

// Sign injection, min/max (spike's f64_min/f64_max: IEEE 754-2019
// minimumNumber/maximumNumber, canonical NaN, invalid on signaling NaNs)

template <float64_t (*Op)(float64_t, float64_t)>
auto binary_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_freg_f64(rd, Op(cpu->read_freg_f64(rs1), cpu->read_freg_f64(rs2)));
  accrue_flags(cpu);
}

// Comparisons

template <bool (*Op)(float64_t, float64_t)>
auto compare_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_reg(rd, static_cast<reg_t>(
                         Op(cpu->read_freg_f64(rs1), cpu->read_freg_f64(rs2))));
  accrue_flags(cpu);
}

auto fclass_d(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_reg(rd, f64_classify(cpu->read_freg_f64(rs1)));
}

// Conversions

auto fcvt_s_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd, f64_to_f32(cpu->read_freg_f64(rs1)));
  accrue_flags(cpu);
}

// Exact, rm is ignored
auto fcvt_d_s(CPU *cpu, reg_t const rd, reg_t const rs1,
              [[maybe_unused]] reg_t const rm) -> void {
  cpu->write_freg_f64(rd, f32_to_f64(cpu->read_freg_f32(rs1)));
  accrue_flags(cpu);
}

auto fcvt_w_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  auto const result =
      f64_to_i32(cpu->read_freg_f64(rs1), to_softfloat_rm(cpu, rm), true);
  cpu->write_sreg_i32(rd, static_cast<int32_t>(result));
  accrue_flags(cpu);
}

auto fcvt_wu_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  auto const result =
      f64_to_ui32(cpu->read_freg_f64(rs1), to_softfloat_rm(cpu, rm), true);
  // Sign extended on RV64
  cpu->write_sreg_i32(rd, static_cast<int32_t>(result));
  accrue_flags(cpu);
}

// Exact, rm is ignored
auto fcvt_d_w(CPU *cpu, reg_t const rd, reg_t const rs1,
              [[maybe_unused]] reg_t const rm) -> void {
  cpu->write_freg_f64(rd, i32_to_f64(static_cast<int32_t>(cpu->read_reg(rs1))));
}

// Exact, rm is ignored
auto fcvt_d_wu(CPU *cpu, reg_t const rd, reg_t const rs1,
               [[maybe_unused]] reg_t const rm) -> void {
  cpu->write_freg_f64(rd,
                      ui32_to_f64(static_cast<uint32_t>(cpu->read_reg(rs1))));
}

// Trace of R-type instructions with float operands and destination
#ifdef PRINT_ASM
auto asm_fff(CPU &cpu, char const *mnemonic, reg_t const rd, reg_t const rs1,
             reg_t const rs2) -> void {
  asm_r(cpu, mnemonic, f_name(rd), f_name(rs1), f_name(rs2));
}
#endif

} // namespace

// --- Public function definitions ---

// Opcodes LOAD-FP, STORE-FP

auto insn_fld(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
#ifdef PRINT_ASM
  asm_mem(cpu, "fld", rd, static_cast<signed_reg_t>(sign_extend(imm12, 12)),
          abi_name_table[rs1]);
#endif
  exec_f<fld>(cpu, jit, "fld", rd, rs1, imm12);
}

auto insn_fsd(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
              reg_t const imm12) -> void {
#ifdef PRINT_ASM
  asm_mem(cpu, "fsd", rs2, static_cast<signed_reg_t>(sign_extend(imm12, 12)),
          abi_name_table[rs1]);
#endif
  exec_f<fsd>(cpu, jit, "fsd", rs1, rs2, imm12);
}

// Compressed loads & stores (C + D)

auto insn_c_fld(CPU &cpu, Translator &jit, reg_t const rd_p, reg_t const rs1_p,
                reg_t const c_uimm8) -> void {
#ifdef PRINT_ASM
  asm_mem(cpu, "c.fld", rd_p, static_cast<signed_reg_t>(c_uimm8),
          abi_name_table[rs1_p]);
#endif
  exec_f<c_fld, c_pc_increment>(cpu, jit, "c_fld", rd_p, rs1_p, c_uimm8);
}

auto insn_c_fsd(CPU &cpu, Translator &jit, reg_t const rs1_p, reg_t const rs2_p,
                reg_t const c_uimm8) -> void {
#ifdef PRINT_ASM
  asm_mem(cpu, "c.fsd", rs2_p, static_cast<signed_reg_t>(c_uimm8),
          abi_name_table[rs1_p]);
#endif
  exec_f<c_fsd, c_pc_increment>(cpu, jit, "c_fsd", rs1_p, rs2_p, c_uimm8);
}

auto insn_c_fldsp(CPU &cpu, Translator &jit, reg_t const rd,
                  reg_t const c_uimm9sp) -> void {
#ifdef PRINT_ASM
  asm_mem(cpu, "c.fldsp", rd, static_cast<signed_reg_t>(c_uimm9sp), "sp");
#endif
  exec_f<c_fld, c_pc_increment>(cpu, jit, "c_fld", rd, reg_t{sp}, c_uimm9sp);
}

auto insn_c_fsdsp(CPU &cpu, Translator &jit, reg_t const c_rs2,
                  reg_t const c_uimm9sp_s) -> void {
#ifdef PRINT_ASM
  asm_mem(cpu, "c.fsdsp", c_rs2, static_cast<signed_reg_t>(c_uimm9sp_s), "sp");
#endif
  exec_f<c_fsd, c_pc_increment>(cpu, jit, "c_fsd", reg_t{sp}, c_rs2,
                                c_uimm9sp_s);
}

// Opcodes MADD, MSUB, NMSUB, NMADD

// rs1 * rs2 + rs3
auto insn_fmadd_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fmadd.d", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fma_d<false, false>>(cpu, jit, "fmadd_d", rd, rs1, rs2, rs3, rm);
}

// rs1 * rs2 - rs3
auto insn_fmsub_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fmsub.d", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fma_d<false, true>>(cpu, jit, "fmsub_d", rd, rs1, rs2, rs3, rm);
}

// -(rs1 * rs2) + rs3
auto insn_fnmsub_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fnmsub.d", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fma_d<true, false>>(cpu, jit, "fnmsub_d", rd, rs1, rs2, rs3, rm);
}

// -(rs1 * rs2) - rs3
auto insn_fnmadd_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fnmadd.d", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fma_d<true, true>>(cpu, jit, "fnmadd_d", rd, rs1, rs2, rs3, rm);
}

// Opcode OP-FP

auto insn_fadd_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fadd.d", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<host_arith_d<f64_add, std::plus<>>>(cpu, jit, "fadd_d", rd, rs1, rs2,
                                             rm);
}

auto insn_fsub_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsub.d", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<host_arith_d<f64_sub, std::minus<>>>(cpu, jit, "fsub_d", rd, rs1, rs2,
                                              rm);
}

auto insn_fmul_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmul.d", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<host_arith_d<f64_mul, std::multiplies<>>>(cpu, jit, "fmul_d", rd, rs1,
                                                   rs2, rm);
}

auto insn_fdiv_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fdiv.d", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<arith_d<f64_div>>(cpu, jit, "fdiv_d", rd, rs1, rs2, rm);
}

auto insn_fsqrt_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsqrt.d", f_name(rd), f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fsqrt_d>(cpu, jit, "fsqrt_d", rd, rs1, rm);
}

auto insn_fsgnj_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_fff(cpu, "fsgnj.d", rd, rs1, rs2);
#endif
  exec_f<binary_d<f64_sgnj>>(cpu, jit, "fsgnj_d", rd, rs1, rs2);
}

auto insn_fsgnjn_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_fff(cpu, "fsgnjn.d", rd, rs1, rs2);
#endif
  exec_f<binary_d<f64_sgnjn>>(cpu, jit, "fsgnjn_d", rd, rs1, rs2);
}

auto insn_fsgnjx_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_fff(cpu, "fsgnjx.d", rd, rs1, rs2);
#endif
  exec_f<binary_d<f64_sgnjx>>(cpu, jit, "fsgnjx_d", rd, rs1, rs2);
}

auto insn_fmin_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_fff(cpu, "fmin.d", rd, rs1, rs2);
#endif
  exec_f<binary_d<f64_min>>(cpu, jit, "fmin_d", rd, rs1, rs2);
}

auto insn_fmax_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_fff(cpu, "fmax.d", rd, rs1, rs2);
#endif
  exec_f<binary_d<f64_max>>(cpu, jit, "fmax_d", rd, rs1, rs2);
}

auto insn_feq_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "feq.d", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<compare_d<f64_eq>>(cpu, jit, "feq_d", rd, rs1, rs2);
}

auto insn_flt_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "flt.d", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<compare_d<f64_lt>>(cpu, jit, "flt_d", rd, rs1, rs2);
}

auto insn_fle_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fle.d", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<compare_d<f64_le>>(cpu, jit, "fle_d", rd, rs1, rs2);
}

auto insn_fclass_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1)
    -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fclass.d", abi_name_table[rd], f_name(rs1));
#endif
  exec_f<fclass_d>(cpu, jit, "fclass_d", rd, rs1);
}

auto insn_fcvt_s_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.d", f_name(rd), f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_s_d>(cpu, jit, "fcvt_s_d", rd, rs1, rm);
}

auto insn_fcvt_d_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.d.s", f_name(rd), f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_d_s>(cpu, jit, "fcvt_d_s", rd, rs1, rm);
}

auto insn_fcvt_w_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.w.d", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_w_d>(cpu, jit, "fcvt_w_d", rd, rs1, rm);
}

auto insn_fcvt_wu_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.wu.d", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_wu_d>(cpu, jit, "fcvt_wu_d", rd, rs1, rm);
}

auto insn_fcvt_d_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.d.w", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_d_w>(cpu, jit, "fcvt_d_w", rd, rs1, rm);
}

auto insn_fcvt_d_wu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.d.wu", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_d_wu>(cpu, jit, "fcvt_d_wu", rd, rs1, rm);
}

#if MACHV_XLEN == 64

// --- RV64D: conversions between double precision and 64 bit integers, and
// moves of the raw bits ---

namespace {

auto fcvt_l_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  auto const result =
      f64_to_i64(cpu->read_freg_f64(rs1), to_softfloat_rm(cpu, rm), true);
  cpu->write_reg(rd, static_cast<reg_t>(result));
  accrue_flags(cpu);
}

auto fcvt_lu_d(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  auto const result =
      f64_to_ui64(cpu->read_freg_f64(rs1), to_softfloat_rm(cpu, rm), true);
  cpu->write_reg(rd, static_cast<reg_t>(result));
  accrue_flags(cpu);
}

auto fcvt_d_l(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f64(rd, i64_to_f64(static_cast<int64_t>(cpu->read_reg(rs1))));
  accrue_flags(cpu);
}

auto fcvt_d_lu(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f64(rd, ui64_to_f64(cpu->read_reg(rs1)));
  accrue_flags(cpu);
}

auto fmv_x_d(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_reg(rd, cpu->read_freg_f64(rs1).v);
}

auto fmv_d_x(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_freg_f64(rd, float64_t{.v = cpu->read_reg(rs1)});
}

} // namespace

auto insn_fcvt_l_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.l.d", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_l_d>(cpu, jit, "fcvt_l_d", rd, rs1, rm);
}

auto insn_fcvt_lu_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.lu.d", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_lu_d>(cpu, jit, "fcvt_lu_d", rd, rs1, rm);
}

auto insn_fcvt_d_l(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.d.l", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_d_l>(cpu, jit, "fcvt_d_l", rd, rs1, rm);
}

auto insn_fcvt_d_lu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.d.lu", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_d_lu>(cpu, jit, "fcvt_d_lu", rd, rs1, rm);
}

auto insn_fmv_x_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1)
    -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmv.x.d", abi_name_table[rd], f_name(rs1));
#endif
  exec_f<fmv_x_d>(cpu, jit, "fmv_x_d", rd, rs1);
}

auto insn_fmv_d_x(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1)
    -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmv.d.x", f_name(rd), abi_name_table[rs1]);
#endif
  exec_f<fmv_d_x>(cpu, jit, "fmv_d_x", rd, rs1);
}

#endif
