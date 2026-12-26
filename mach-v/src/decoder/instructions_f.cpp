/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V F extension.
 *
 * The instructions are implemented once, in the functions of
 * decoder/f_lib.hpp. insn_* execute them directly and, in DBT mode, translate
 * them into a call of the same function through a constant function pointer
 * (see GCCJIT::translate_call()).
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
#include <decoder/f_lib.hpp>
#include <decoder/instructions.hpp>
#include <functional>
#include <jit/translator.hpp>
#include <mmu/mmu.hpp>
#include <utility/utility.hpp>
#ifdef PRINT_ASM
#include <array>
#include <format>
#include <string>
#endif

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// --- Private globals ---

namespace {

// Shared with the D extension
using namespace fpu; // NOLINT(google-build-using-namespace): helpers of F and D

constexpr uint32_t f32_sign_mask = 0x80000000U;

// fcsr layout: fflags in bits 0-4, frm in bits 5-7. fflags and frm are only
// views of fcsr, so only csrs[fcsr] holds state.
constexpr reg_t fcsr_mask = 0xffU;

// --- Private function definitions ---

auto negate(float32_t const value) -> float32_t {
  return float32_t{value.v ^ f32_sign_mask};
}

constexpr uint32_t single_bytes = 4;

// Loaded single-precision values are NaN-boxed
auto load_f32(CPU *cpu, reg_t const rd, reg_t const address) -> bool {
  uint32_t value = 0;
  if (!MMU::mmu_read(address, &value, single_bytes)) {
    return false;
  }
  cpu->write_freg_f32(rd, float32_t{value});
  return true;
}

// Stores the low bits, whether they are NaN-boxed or not
auto store_f32(CPU *cpu, reg_t const rs2, reg_t const address) -> bool {
  return MMU::mmu_write(address, cpu->freg_ptr(rs2), single_bytes);
}

auto f32_is_nan(float32_t const value) -> bool {
  return (~value.v & 0x7f800000U) == 0 && (value.v & 0x007fffffU) != 0;
}

// IEEE 754-2019 minimumNumber / maximumNumber, as required by RISC-V F 2.2
auto f32_min_max(float32_t const lhs, float32_t const rhs, bool const is_max)
    -> float32_t {
  if (f32_isSignalingNaN(lhs) || f32_isSignalingNaN(rhs)) {
    softfloat_raiseFlags(softfloat_flag_invalid);
  }
  auto const lhs_nan = f32_is_nan(lhs);
  auto const rhs_nan = f32_is_nan(rhs);
  if (lhs_nan && rhs_nan) {
    return float32_t{f32_canonical_nan};
  }
  if (lhs_nan) {
    return rhs;
  }
  if (rhs_nan) {
    return lhs;
  }
  // -0.0 is considered smaller than +0.0
  auto const lhs_less = f32_lt_quiet(lhs, rhs) ||
                        (f32_eq(lhs, rhs) && (lhs.v & f32_sign_mask) != 0);
  return lhs_less != is_max ? lhs : rhs;
}

// The value of an int32_t or uint32_t in an x register: sign extended, also
// that of the unsigned conversions
auto from_i32(uint_fast32_t const value) -> reg_t {
  return static_cast<reg_t>(
      static_cast<signed_reg_t>(static_cast<int32_t>(value)));
}

auto fadd_s(CPU *cpu, float32_t const lhs, float32_t const rhs, reg_t const rm)
    -> float32_t {
  return compute<f32_add, std::plus<>>(cpu, rm, lhs, rhs);
}

auto fsub_s(CPU *cpu, float32_t const lhs, float32_t const rhs, reg_t const rm)
    -> float32_t {
  return compute<f32_sub, std::minus<>>(cpu, rm, lhs, rhs);
}

auto fmul_s(CPU *cpu, float32_t const lhs, float32_t const rhs, reg_t const rm)
    -> float32_t {
  return compute<f32_mul, std::multiplies<>>(cpu, rm, lhs, rhs);
}

auto fdiv_s(CPU *cpu, float32_t const lhs, float32_t const rhs, reg_t const rm)
    -> float32_t {
  return compute<f32_div, std::divides<>>(cpu, rm, lhs, rhs);
}

auto fsqrt_s(CPU *cpu, float32_t const value, reg_t const rm) -> float32_t {
  return compute<f32_sqrt, HostSqrt>(cpu, rm, value);
}

template <bool IsMax>
auto min_max_s(CPU *cpu, float32_t const lhs, float32_t const rhs)
    -> float32_t {
  auto const result = f32_min_max(lhs, rhs, IsMax);
  accrue_flags(cpu);
  return result;
}

// lhs * rhs + addend, with the product and/or the addend negated. Negating an
// operand is exact, and the result is computed with a single rounding, so
// (-a) * b + (-c) is -(a * b) - c exactly. NaN results are canonical anyway.
template <bool NegateProduct, bool NegateAddend>
auto fma_s(CPU *cpu, float32_t const lhs, float32_t const rhs,
           float32_t const addend, reg_t const rm) -> float32_t {
  return compute<f32_mulAdd, HostFma>(cpu, rm,
                                      NegateProduct ? negate(lhs) : lhs, rhs,
                                      NegateAddend ? negate(addend) : addend);
}

auto fclass_s(CPU * /*cpu*/, float32_t const value) -> reg_t {
  return f32_classify(value);
}

auto fcvt_s_w(CPU *cpu, reg_t const value, reg_t const rm) -> float32_t {
  set_rounding_mode(cpu, rm);
  auto const result = i32_to_f32(static_cast<int32_t>(value));
  accrue_flags(cpu);
  return result;
}

auto fcvt_s_wu(CPU *cpu, reg_t const value, reg_t const rm) -> float32_t {
  set_rounding_mode(cpu, rm);
  auto const result = ui32_to_f32(static_cast<uint32_t>(value));
  accrue_flags(cpu);
  return result;
}

auto fcvt_w_s(CPU *cpu, float32_t const value, reg_t const rm) -> reg_t {
  auto const result = f32_to_i32(value, to_softfloat_rm(cpu, rm), true);
  accrue_flags(cpu);
  return from_i32(static_cast<uint_fast32_t>(result));
}

auto fcvt_wu_s(CPU *cpu, float32_t const value, reg_t const rm) -> reg_t {
  auto const result = f32_to_ui32(value, to_softfloat_rm(cpu, rm), true);
  accrue_flags(cpu);
  return from_i32(result);
}

} // namespace

// --- Public function definitions ---

auto insn_csr_float(CPU &cpu, Translator &jit, reg_t const rd, reg_t const src,
                    reg_t const csr, reg_t const op) -> void {
#ifdef PRINT_ASM
  constexpr auto mnemonics = std::to_array<char const *>(
      {"csrrw", "csrrs", "csrrc", "", "csrrwi", "csrrsi", "csrrci", ""});
  auto const src_str = (op & csr_op_imm) != 0
                           ? std::format("{}", src)
                           : std::string(abi_name_table[src]);
  cpu.asm_string += std::format("    {} {}, {}, {}", mnemonics.at(op),
                                abi_name_table[rd], csr_name(csr), src_str);
#endif
  csr_float(&cpu, rd, src, csr, op);
  if (jit.enabled) {
    auto const registers = (op & csr_op_imm) != 0
                               ? writes(XReg{rd})
                               : reads(XReg{src}) | writes(XReg{rd});
    jit.translate_call<csr_float_compiled>(cpu, "csr_float", pc_increment,
                                           registers, rd, src, csr, op);
  }
  cpu.write_pc_rel(pc_increment);
}

// Opcode LOAD-FP

auto insn_flw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format(
      "    flw {}, {}({})", f_name(rd),
      static_cast<signed_reg_t>(sign_extend(imm12, 12)), abi_name_table[rs1]);
#endif
  load_fp<load_f32, single_bytes>(cpu, jit, rd, rs1, sign_extend(imm12, 12));
}

// Opcode STORE-FP

auto insn_fsw(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
              reg_t const imm12) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format(
      "    fsw {}, {}({})", f_name(rs2),
      static_cast<signed_reg_t>(sign_extend(imm12, 12)), abi_name_table[rs1]);
#endif
  store_fp<store_f32, single_bytes>(cpu, jit, rs2, rs1, sign_extend(imm12, 12));
}

// Compressed loads & stores (C + F, RV32 only: RV64 has c.ld, c.sd, c.ldsp,
// c.sdsp in their place)

#if MACHV_XLEN == 32

auto insn_c_flw(CPU &cpu, Translator &jit, reg_t const rd_p, reg_t const rs1_p,
                reg_t const c_uimm7) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    c.flw {}, {}({})", f_name(rd_p), c_uimm7,
                                abi_name_table[rs1_p]);
#endif
  load_fp<load_f32, single_bytes, c_pc_increment>(cpu, jit, rd_p, rs1_p,
                                                  c_uimm7);
}

auto insn_c_fsw(CPU &cpu, Translator &jit, reg_t const rs1_p, reg_t const rs2_p,
                reg_t const c_uimm7) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    c.fsw {}, {}({})", f_name(rs2_p), c_uimm7,
                                abi_name_table[rs1_p]);
#endif
  store_fp<store_f32, single_bytes, c_pc_increment>(cpu, jit, rs2_p, rs1_p,
                                                    c_uimm7);
}

auto insn_c_flwsp(CPU &cpu, Translator &jit, reg_t const rd,
                  reg_t const c_uimm8sp) -> void {
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    c.flwsp {}, {}(sp)", f_name(rd), c_uimm8sp);
#endif
  load_fp<load_f32, single_bytes, c_pc_increment>(cpu, jit, rd, sp, c_uimm8sp);
}

auto insn_c_fswsp(CPU &cpu, Translator &jit, reg_t const c_rs2,
                  reg_t const c_uimm8sp_s) -> void {
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    c.fswsp {}, {}(sp)", f_name(c_rs2), c_uimm8sp_s);
#endif
  store_fp<store_f32, single_bytes, c_pc_increment>(cpu, jit, c_rs2, sp,
                                                    c_uimm8sp_s);
}

#endif

// Opcodes MADD, MSUB, NMSUB, NMADD

auto insn_fmadd_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fmadd.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_rounded<fma_s<false, false>>(cpu, jit, "fmadd_s", rm, FReg{rd},
                                    FReg{rs1}, FReg{rs2}, FReg{rs3});
}

auto insn_fmsub_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fmsub.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_rounded<fma_s<false, true>>(cpu, jit, "fmsub_s", rm, FReg{rd}, FReg{rs1},
                                   FReg{rs2}, FReg{rs3});
}

auto insn_fnmadd_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fnmadd.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_rounded<fma_s<true, true>>(cpu, jit, "fnmadd_s", rm, FReg{rd}, FReg{rs1},
                                  FReg{rs2}, FReg{rs3});
}

auto insn_fnmsub_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fnmsub.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_rounded<fma_s<true, false>>(cpu, jit, "fnmsub_s", rm, FReg{rd},
                                   FReg{rs1}, FReg{rs2}, FReg{rs3});
}

// Opcode OP-FP

auto insn_fadd_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fadd.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_rounded<fadd_s>(cpu, jit, "fadd_s", rm, FReg{rd}, FReg{rs1}, FReg{rs2});
}

auto insn_fsub_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsub.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_rounded<fsub_s>(cpu, jit, "fsub_s", rm, FReg{rd}, FReg{rs1}, FReg{rs2});
}

auto insn_fmul_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmul.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_rounded<fmul_s>(cpu, jit, "fmul_s", rm, FReg{rd}, FReg{rs1}, FReg{rs2});
}

auto insn_fdiv_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fdiv.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_rounded<fdiv_s>(cpu, jit, "fdiv_s", rm, FReg{rd}, FReg{rs1}, FReg{rs2});
}

auto insn_fsqrt_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsqrt.s", f_name(rd), f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_rounded<fsqrt_s>(cpu, jit, "fsqrt_s", rm, FReg{rd}, FReg{rs1});
}

auto insn_fmin_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmin.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<min_max_s<false>>(cpu, jit, "fmin_s", FReg{rd}, FReg{rs1}, FReg{rs2});
}

auto insn_fmax_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmax.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<min_max_s<true>>(cpu, jit, "fmax_s", FReg{rd}, FReg{rs1}, FReg{rs2});
}

auto insn_fsgnj_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsgnj.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  sign_fp<f32_sgnj, SignOp::copy, single_bytes>(cpu, jit, rd, rs1, rs2);
}

auto insn_fsgnjn_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsgnjn.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  sign_fp<f32_sgnjn, SignOp::negate, single_bytes>(cpu, jit, rd, rs1, rs2);
}

auto insn_fsgnjx_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsgnjx.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  sign_fp<f32_sgnjx, SignOp::xor_, single_bytes>(cpu, jit, rd, rs1, rs2);
}

auto insn_fcvt_s_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.w", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_rounded<fcvt_s_w>(cpu, jit, "fcvt_s_w", rm, FReg{rd}, XReg{rs1});
}

auto insn_fcvt_s_wu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.wu", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_rounded<fcvt_s_wu>(cpu, jit, "fcvt_s_wu", rm, FReg{rd}, XReg{rs1});
}

auto insn_fcvt_w_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.w.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_rounded<fcvt_w_s>(cpu, jit, "fcvt_w_s", rm, XReg{rd}, FReg{rs1});
}

auto insn_fcvt_wu_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.wu.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_rounded<fcvt_wu_s>(cpu, jit, "fcvt_wu_s", rm, XReg{rd}, FReg{rs1});
}

auto insn_fmv_w_x(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1)
    -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmv.w.x", f_name(rd), abi_name_table[rs1]);
#endif
  cpu.write_freg_f32(rd, float32_t{static_cast<uint32_t>(cpu.read_reg(rs1))});
  if (jit.enabled) {
    jit.translate_move_x_to_f(cpu, rd, rs1, single_bytes, pc_increment);
  }
  cpu.write_pc_rel(pc_increment);
}

auto insn_fmv_x_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1)
    -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmv.x.w", abi_name_table[rd], f_name(rs1));
#endif
  // The low 32 bits, whether NaN-boxed or not
  cpu.write_sreg_i32(
      rd, static_cast<int32_t>(static_cast<uint32_t>(*cpu.freg_ptr(rs1))));
  if (jit.enabled) {
    jit.translate_move_f_to_x(cpu, rd, rs1, single_bytes, pc_increment);
  }
  cpu.write_pc_rel(pc_increment);
}

auto insn_feq_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "feq.s", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<compare<f32_eq, std::equal_to<>, float32_t>>(
      cpu, jit, "feq_s", XReg{rd}, FReg{rs1}, FReg{rs2});
}

auto insn_flt_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "flt.s", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<compare<f32_lt, std::less<>, float32_t>>(cpu, jit, "flt_s", XReg{rd},
                                                  FReg{rs1}, FReg{rs2});
}

auto insn_fle_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fle.s", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<compare<f32_le, std::less_equal<>, float32_t>>(
      cpu, jit, "fle_s", XReg{rd}, FReg{rs1}, FReg{rs2});
}

auto insn_fclass_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1)
    -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fclass.s", abi_name_table[rd], f_name(rs1));
#endif
  exec_f<fclass_s>(cpu, jit, "fclass_s", XReg{rd}, FReg{rs1});
}

// --- Inner F instructions, used in interpreted & JIT mode ---

auto csr_float(CPU *cpu, reg_t const rd, reg_t const src, reg_t const csr,
               reg_t const op) -> void {
  auto const value = cpu->csrs[fcsr];
  reg_t old_value = 0;
  reg_t view_mask = 0;
  reg_t view_shift = 0;
  switch (csr) {
  case fflags:
    view_mask = fflags_mask;
    break;
  case frm:
    view_mask = frm_mask;
    view_shift = frm_shift;
    break;
  default:
    view_mask = fcsr_mask;
    break;
  }
  old_value = (value >> view_shift) & view_mask;

  auto const is_imm = (op & csr_op_imm) != 0;
  auto const src_value = is_imm ? src : cpu->read_reg(src);
  reg_t new_value = 0;
  // csrrs/csrrc with x0 or zimm 0 as source don't write
  auto do_write = true;
  switch (op & ~csr_op_imm) {
  case csr_op_rw:
    new_value = src_value;
    break;
  case csr_op_rs:
    new_value = old_value | src_value;
    do_write = src != 0;
    break;
  default:
    new_value = old_value & ~src_value;
    do_write = src != 0;
    break;
  }
  if (do_write) {
    cpu->csrs[fcsr] = (value & ~(view_mask << view_shift)) |
                      ((new_value & view_mask) << view_shift);
  }
  cpu->write_reg(rd, old_value);
}

auto csr_float_compiled(CPU *cpu, reg_t const rd, reg_t const src,
                        reg_t const csr, reg_t const op) -> bool {
  auto const old_fcsr = cpu->csrs[fcsr];
  auto const old_rd = cpu->read_reg(rd);
  csr_float(cpu, rd, src, csr, op);
  if (is_frm_reserved(cpu)) [[unlikely]] {
    cpu->csrs[fcsr] = old_fcsr;
    cpu->write_reg(rd, old_rd);
    return false;
  }
  return true;
}

#if MACHV_XLEN == 64

// --- RV64F: conversions between single precision and 64 bit integers ---

namespace {

auto fcvt_l_s(CPU *cpu, float32_t const value, reg_t const rm) -> reg_t {
  auto const result = f32_to_i64(value, to_softfloat_rm(cpu, rm), true);
  accrue_flags(cpu);
  return static_cast<reg_t>(result);
}

auto fcvt_lu_s(CPU *cpu, float32_t const value, reg_t const rm) -> reg_t {
  auto const result = f32_to_ui64(value, to_softfloat_rm(cpu, rm), true);
  accrue_flags(cpu);
  return result;
}

auto fcvt_s_l(CPU *cpu, reg_t const value, reg_t const rm) -> float32_t {
  set_rounding_mode(cpu, rm);
  auto const result = i64_to_f32(static_cast<int64_t>(value));
  accrue_flags(cpu);
  return result;
}

auto fcvt_s_lu(CPU *cpu, reg_t const value, reg_t const rm) -> float32_t {
  set_rounding_mode(cpu, rm);
  auto const result = ui64_to_f32(value);
  accrue_flags(cpu);
  return result;
}

} // namespace

auto insn_fcvt_l_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.l.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_rounded<fcvt_l_s>(cpu, jit, "fcvt_l_s", rm, XReg{rd}, FReg{rs1});
}

auto insn_fcvt_lu_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.lu.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_rounded<fcvt_lu_s>(cpu, jit, "fcvt_lu_s", rm, XReg{rd}, FReg{rs1});
}

auto insn_fcvt_s_l(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.l", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_rounded<fcvt_s_l>(cpu, jit, "fcvt_s_l", rm, FReg{rd}, XReg{rs1});
}

auto insn_fcvt_s_lu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.lu", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_rounded<fcvt_s_lu>(cpu, jit, "fcvt_s_lu", rm, FReg{rd}, XReg{rs1});
}

#endif
