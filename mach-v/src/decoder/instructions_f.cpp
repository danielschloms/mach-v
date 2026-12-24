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
  exec_f<csr_float>(cpu, jit, "csr_float", rd, src, csr, op);
}

// Opcode LOAD-FP

auto insn_flw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
              reg_t const imm12) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format(
      "    flw {}, {}({})", f_name(rd),
      static_cast<signed_reg_t>(sign_extend(imm12, 12)), abi_name_table[rs1]);
#endif
  exec_f<flw>(cpu, jit, "flw", rd, rs1, imm12);
}

// Opcode STORE-FP

auto insn_fsw(CPU &cpu, Translator &jit, reg_t const rs1, reg_t const rs2,
              reg_t const imm12) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format(
      "    fsw {}, {}({})", f_name(rs2),
      static_cast<signed_reg_t>(sign_extend(imm12, 12)), abi_name_table[rs1]);
#endif
  exec_f<fsw>(cpu, jit, "fsw", rs1, rs2, imm12);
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
  exec_f<c_flw, c_pc_increment>(cpu, jit, "c_flw", rd_p, rs1_p, c_uimm7);
}

auto insn_c_fsw(CPU &cpu, Translator &jit, reg_t const rs1_p, reg_t const rs2_p,
                reg_t const c_uimm7) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    c.fsw {}, {}({})", f_name(rs2_p), c_uimm7,
                                abi_name_table[rs1_p]);
#endif
  exec_f<c_fsw, c_pc_increment>(cpu, jit, "c_fsw", rs1_p, rs2_p, c_uimm7);
}

auto insn_c_flwsp(CPU &cpu, Translator &jit, reg_t const rd,
                  reg_t const c_uimm8sp) -> void {
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    c.flwsp {}, {}(sp)", f_name(rd), c_uimm8sp);
#endif
  exec_f<c_flw, c_pc_increment>(cpu, jit, "c_flw", rd, reg_t{sp}, c_uimm8sp);
}

auto insn_c_fswsp(CPU &cpu, Translator &jit, reg_t const c_rs2,
                  reg_t const c_uimm8sp_s) -> void {
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    c.fswsp {}, {}(sp)", f_name(c_rs2), c_uimm8sp_s);
#endif
  exec_f<c_fsw, c_pc_increment>(cpu, jit, "c_fsw", reg_t{sp}, c_rs2,
                                c_uimm8sp_s);
}

#endif

// Opcodes MADD, MSUB, NMSUB, NMADD

auto insn_fmadd_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fmadd.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fmadd_s>(cpu, jit, "fmadd_s", rd, rs1, rs2, rs3, rm);
}

auto insn_fmsub_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fmsub.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fmsub_s>(cpu, jit, "fmsub_s", rd, rs1, rs2, rs3, rm);
}

auto insn_fnmadd_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fnmadd.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fnmadd_s>(cpu, jit, "fnmadd_s", rd, rs1, rs2, rs3, rm);
}

auto insn_fnmsub_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fnmsub.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fnmsub_s>(cpu, jit, "fnmsub_s", rd, rs1, rs2, rs3, rm);
}

// Opcode OP-FP

auto insn_fadd_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fadd.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<fadd_s>(cpu, jit, "fadd_s", rd, rs1, rs2, rm);
}

auto insn_fsub_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsub.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<fsub_s>(cpu, jit, "fsub_s", rd, rs1, rs2, rm);
}

auto insn_fmul_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmul.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<fmul_s>(cpu, jit, "fmul_s", rd, rs1, rs2, rm);
}

auto insn_fdiv_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fdiv.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<fdiv_s>(cpu, jit, "fdiv_s", rd, rs1, rs2, rm);
}

auto insn_fsqrt_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsqrt.s", f_name(rd), f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fsqrt_s>(cpu, jit, "fsqrt_s", rd, rs1, rm);
}

auto insn_fmin_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmin.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fmin_s>(cpu, jit, "fmin_s", rd, rs1, rs2);
}

auto insn_fmax_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                 reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmax.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fmax_s>(cpu, jit, "fmax_s", rd, rs1, rs2);
}

auto insn_fsgnj_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsgnj.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fsgnj_s>(cpu, jit, "fsgnj_s", rd, rs1, rs2);
}

auto insn_fsgnjn_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsgnjn.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fsgnjn_s>(cpu, jit, "fsgnjn_s", rd, rs1, rs2);
}

auto insn_fsgnjx_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsgnjx.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fsgnjx_s>(cpu, jit, "fsgnjx_s", rd, rs1, rs2);
}

auto insn_fcvt_s_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.w", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_s_w>(cpu, jit, "fcvt_s_w", rd, rs1, rm);
}

auto insn_fcvt_s_wu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.wu", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_s_wu>(cpu, jit, "fcvt_s_wu", rd, rs1, rm);
}

auto insn_fcvt_w_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.w.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_w_s>(cpu, jit, "fcvt_w_s", rd, rs1, rm);
}

auto insn_fcvt_wu_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.wu.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_wu_s>(cpu, jit, "fcvt_wu_s", rd, rs1, rm);
}

auto insn_fmv_w_x(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1)
    -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmv.w.x", f_name(rd), abi_name_table[rs1]);
#endif
  exec_f<fmv_w_x>(cpu, jit, "fmv_w_x", rd, rs1);
}

auto insn_fmv_x_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1)
    -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmv.x.w", abi_name_table[rd], f_name(rs1));
#endif
  exec_f<fmv_x_w>(cpu, jit, "fmv_x_w", rd, rs1);
}

auto insn_feq_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "feq.s", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<feq_s>(cpu, jit, "feq_s", rd, rs1, rs2);
}

auto insn_flt_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "flt.s", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<flt_s>(cpu, jit, "flt_s", rd, rs1, rs2);
}

auto insn_fle_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fle.s", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<fle_s>(cpu, jit, "fle_s", rd, rs1, rs2);
}

auto insn_fclass_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1)
    -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fclass.s", abi_name_table[rd], f_name(rs1));
#endif
  exec_f<fclass_s>(cpu, jit, "fclass_s", rd, rs1);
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

namespace {
// Loaded single-precision values are NaN-boxed
auto load_f32(CPU *cpu, reg_t const rd, reg_t const address) -> void {
  uint32_t value = 0;
  if (MMU::mmu_read(address, &value, sizeof(value))) {
    cpu->write_freg_f32(rd, float32_t{value});
  }
}
} // namespace

auto flw(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void {
  load_f32(cpu, rd, cpu->read_reg(rs1) + sign_extend(imm12, 12));
}

auto fsw(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const imm12)
    -> void {
  auto const memory_address = cpu->read_reg(rs1) + sign_extend(imm12, 12);
  constexpr auto n_store_bytes = 4;
  MMU::mmu_write(memory_address, cpu->freg_ptr(rs2), n_store_bytes);
}

auto c_flw(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const uimm)
    -> void {
  load_f32(cpu, rd, cpu->read_reg(rs1) + uimm);
}

auto c_fsw(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const uimm)
    -> void {
  auto const memory_address = cpu->read_reg(rs1) + uimm;
  constexpr auto n_store_bytes = 4;
  MMU::mmu_write(memory_address, cpu->freg_ptr(rs2), n_store_bytes);
}

auto fadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  cpu->write_freg_f32(
      rd, compute<f32_add, std::plus<>>(cpu, rm, cpu->read_freg_f32(rs1),
                                        cpu->read_freg_f32(rs2)));
}

auto fsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  cpu->write_freg_f32(
      rd, compute<f32_sub, std::minus<>>(cpu, rm, cpu->read_freg_f32(rs1),
                                         cpu->read_freg_f32(rs2)));
}

auto fmul_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  cpu->write_freg_f32(
      rd, compute<f32_mul, std::multiplies<>>(cpu, rm, cpu->read_freg_f32(rs1),
                                              cpu->read_freg_f32(rs2)));
}

auto fdiv_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  cpu->write_freg_f32(
      rd, compute<f32_div, std::divides<>>(cpu, rm, cpu->read_freg_f32(rs1),
                                           cpu->read_freg_f32(rs2)));
}

auto fsqrt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  cpu->write_freg_f32(
      rd, compute<f32_sqrt, HostSqrt>(cpu, rm, cpu->read_freg_f32(rs1)));
}

auto fmin_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_freg_f32(
      rd, f32_min_max(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2), false));
  accrue_flags(cpu);
}

auto fmax_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_freg_f32(
      rd, f32_min_max(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2), true));
  accrue_flags(cpu);
}

// Negating an operand is exact, and the result is computed with a single
// rounding, so (-a) * b + (-c) is -(a * b) - c exactly. NaN results are
// canonical anyway.

// rs1 * rs2 + rs3
auto fmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void {
  cpu->write_freg_f32(
      rd, compute<f32_mulAdd, HostFma>(cpu, rm, cpu->read_freg_f32(rs1),
                                       cpu->read_freg_f32(rs2),
                                       cpu->read_freg_f32(rs3)));
}

// rs1 * rs2 - rs3
auto fmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void {
  cpu->write_freg_f32(
      rd, compute<f32_mulAdd, HostFma>(cpu, rm, cpu->read_freg_f32(rs1),
                                       cpu->read_freg_f32(rs2),
                                       negate(cpu->read_freg_f32(rs3))));
}

// -(rs1 * rs2) - rs3
auto fnmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void {
  cpu->write_freg_f32(
      rd, compute<f32_mulAdd, HostFma>(cpu, rm, negate(cpu->read_freg_f32(rs1)),
                                       cpu->read_freg_f32(rs2),
                                       negate(cpu->read_freg_f32(rs3))));
}

// -(rs1 * rs2) + rs3
auto fnmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void {
  cpu->write_freg_f32(
      rd, compute<f32_mulAdd, HostFma>(cpu, rm, negate(cpu->read_freg_f32(rs1)),
                                       cpu->read_freg_f32(rs2),
                                       cpu->read_freg_f32(rs3)));
}

// int -> f
auto fcvt_s_w(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd, i32_to_f32(static_cast<int32_t>(cpu->read_reg(rs1))));
  accrue_flags(cpu);
}

auto fcvt_s_wu(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd,
                      ui32_to_f32(static_cast<uint32_t>(cpu->read_reg(rs1))));
  accrue_flags(cpu);
}

// f -> int
auto fcvt_w_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  auto const result =
      f32_to_i32(cpu->read_freg_f32(rs1), to_softfloat_rm(cpu, rm), true);
  cpu->write_sreg_i32(rd, static_cast<int32_t>(result));
  accrue_flags(cpu);
}

auto fcvt_wu_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  auto const result =
      f32_to_ui32(cpu->read_freg_f32(rs1), to_softfloat_rm(cpu, rm), true);
  // Sign extended on RV64
  cpu->write_sreg_i32(rd, static_cast<int32_t>(result));
  accrue_flags(cpu);
}

auto fsgnj_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_freg_f32(
      rd, f32_sgnj(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
}

auto fsgnjn_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_freg_f32(
      rd, f32_sgnjn(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
}

auto fsgnjx_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_freg_f32(
      rd, f32_sgnjx(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
}

// reg -> freg
auto fmv_w_x(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_freg_f32(
      rd, float32_t{.v = static_cast<uint32_t>(cpu->read_reg(rs1))});
}

// freg -> reg: the low 32 bits, whether NaN-boxed or not
auto fmv_x_w(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_sreg_i32(rd, static_cast<int32_t>(
                              static_cast<uint32_t>(cpu->f_registers.at(rs1))));
}

auto feq_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  cpu->write_reg(rd, static_cast<reg_t>(f32_eq(cpu->read_freg_f32(rs1),
                                               cpu->read_freg_f32(rs2))));
  accrue_flags(cpu);
}

auto flt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  cpu->write_reg(rd, static_cast<reg_t>(f32_lt(cpu->read_freg_f32(rs1),
                                               cpu->read_freg_f32(rs2))));
  accrue_flags(cpu);
}

auto fle_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  cpu->write_reg(rd, static_cast<reg_t>(f32_le(cpu->read_freg_f32(rs1),
                                               cpu->read_freg_f32(rs2))));
  accrue_flags(cpu);
}

auto fclass_s(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_reg(rd, f32_classify(cpu->read_freg_f32(rs1)));
}

#if MACHV_XLEN == 64

// --- RV64F: conversions between single precision and 64 bit integers ---

namespace {

auto fcvt_l_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  auto const result =
      f32_to_i64(cpu->read_freg_f32(rs1), to_softfloat_rm(cpu, rm), true);
  cpu->write_reg(rd, static_cast<reg_t>(result));
  accrue_flags(cpu);
}

auto fcvt_lu_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  auto const result =
      f32_to_ui64(cpu->read_freg_f32(rs1), to_softfloat_rm(cpu, rm), true);
  cpu->write_reg(rd, static_cast<reg_t>(result));
  accrue_flags(cpu);
}

auto fcvt_s_l(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd, i64_to_f32(static_cast<int64_t>(cpu->read_reg(rs1))));
  accrue_flags(cpu);
}

auto fcvt_s_lu(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd, ui64_to_f32(cpu->read_reg(rs1)));
  accrue_flags(cpu);
}

} // namespace

auto insn_fcvt_l_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.l.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_l_s>(cpu, jit, "fcvt_l_s", rd, rs1, rm);
}

auto insn_fcvt_lu_s(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.lu.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_lu_s>(cpu, jit, "fcvt_lu_s", rd, rs1, rm);
}

auto insn_fcvt_s_l(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.l", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_s_l>(cpu, jit, "fcvt_s_l", rd, rs1, rm);
}

auto insn_fcvt_s_lu(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.lu", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_s_lu>(cpu, jit, "fcvt_s_lu", rd, rs1, rm);
}

#endif
