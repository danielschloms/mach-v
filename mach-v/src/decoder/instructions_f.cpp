/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V F extension.
 *
 * The instructions are implemented once, in the functions of
 * decoder/f_lib.hpp. insn_* execute them directly and, in DBT mode, translate
 * them into a call of the same function through a constant function pointer
 * (see gccjit::PointerCall).
 */

extern "C" {
#include "softfloat.h"
#include "softfloat_patches.h"
}
#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <decoder/f_lib.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/wrapper.hpp>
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

constexpr auto pc_increment = 4;
constexpr auto c_pc_increment = 2;

constexpr uint32_t f32_sign_mask = 0x80000000U;
constexpr uint32_t f32_canonical_nan = 0x7fc00000U;

// fcsr layout: fflags in bits 0-4, frm in bits 5-7. fflags and frm are only
// views of fcsr, so only csrs[fcsr] holds state.
constexpr reg_t fflags_mask = 0x1fU;
constexpr reg_t frm_shift = 5;
constexpr reg_t frm_mask = 0x7U;
constexpr reg_t fcsr_mask = 0xffU;

// --- Private function definitions ---

auto read_frm(CPU const *cpu) -> reg_t {
  return (cpu->csrs[fcsr] >> frm_shift) & frm_mask;
}

auto to_softfloat_rm(CPU const *cpu, reg_t const rm) -> uint_fast8_t {
  // The RISC-V rounding modes RNE, RTZ, RDN, RUP, RMM have the same encoding
  // as the softfloat ones
  auto const resolved = rm == rm_dyn ? read_frm(cpu) : rm;
  if (resolved > rm_rmm) [[unlikely]] {
    // Reserved, should raise an illegal instruction exception
    // TODO: error handling
    return softfloat_round_near_even;
  }
  return static_cast<uint_fast8_t>(resolved);
}

auto set_rounding_mode(CPU const *cpu, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
}

// Accrue the exception flags of the last softfloat operation(s) into fflags.
// The softfloat flags have the same layout as fflags.
auto accrue_flags(CPU *cpu) -> void {
  cpu->csrs[fcsr] |= softfloat_exceptionFlags & fflags_mask;
  softfloat_exceptionFlags = 0;
}

auto f32_is_nan(float32_t const value) -> bool {
  return (~value.v & 0x7f800000U) == 0 && (value.v & 0x007fffffU) != 0;
}

// IEEE 754-2019 minimumNumber / maximumNumber, as required by RISC-V F 2.2
auto f32_min_max(float32_t const a, float32_t const b, bool const is_max)
    -> float32_t {
  if (f32_isSignalingNaN(a) || f32_isSignalingNaN(b)) {
    softfloat_raiseFlags(softfloat_flag_invalid);
  }
  auto const a_nan = f32_is_nan(a);
  auto const b_nan = f32_is_nan(b);
  if (a_nan && b_nan) {
    return float32_t{f32_canonical_nan};
  }
  if (a_nan) {
    return b;
  }
  if (b_nan) {
    return a;
  }
  // -0.0 is considered smaller than +0.0
  auto const a_less =
      f32_lt_quiet(a, b) || (f32_eq(a, b) && (a.v & f32_sign_mask) != 0);
  return a_less != is_max ? a : b;
}

/**
 * @brief Execute F, then translate a call to it and advance the PC.
 */
template <auto F, reg_t Increment = pc_increment, typename... Args>
[[gnu::always_inline]] inline auto
exec_f(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
       [[maybe_unused]] char const *name, Args const... args) -> void {
  F(&cpu, args...);
#ifndef INTERPRETED
  gccjit::PointerCall<F>::jit_add(jit, cpu, name, Increment, args...);
#endif
  cpu.write_pc_rel(Increment);
}

#ifdef PRINT_ASM
constexpr auto rm_names = std::to_array<char const *>(
    {"rne", "rtz", "rdn", "rup", "rmm", "", "", ""});

auto f_name(reg_t const reg) -> std::string { return std::format("f{}", reg); }

auto rm_suffix(reg_t const rm) -> std::string {
  return rm == rm_dyn ? std::string{} : std::format(", {}", rm_names.at(rm));
}

auto asm_r(CPU &cpu, char const *mnemonic, std::string const &rd,
           std::string const &rs1, std::string const &rs2 = {},
           std::string const &suffix = {}) -> void {
  cpu.asm_string += std::format("    {} {}, {}", mnemonic, rd, rs1);
  if (!rs2.empty()) {
    cpu.asm_string += std::format(", {}", rs2);
  }
  cpu.asm_string += suffix;
}

auto asm_r4(CPU &cpu, char const *mnemonic, reg_t const rd, reg_t const rs1,
            reg_t const rs2, reg_t const rs3, reg_t const rm) -> void {
  cpu.asm_string +=
      std::format("    {} {}, {}, {}, {}{}", mnemonic, f_name(rd), f_name(rs1),
                  f_name(rs2), f_name(rs3), rm_suffix(rm));
}
#endif

} // namespace

// --- Public function definitions ---

auto insn_csr_float(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    reg_t const rd, reg_t const src, reg_t const csr,
                    reg_t const op) -> void {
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

auto insn_flw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const imm12) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format(
      "    flw {}, {}({})", f_name(rd),
      static_cast<signed_reg_t>(sign_extend(imm12, 12)), abi_name_table[rs1]);
#endif
  exec_f<flw>(cpu, jit, "flw", rd, rs1, imm12);
}

// Opcode STORE-FP

auto insn_fsw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
              reg_t const rs2, reg_t const imm12) -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format(
      "    fsw {}, {}({})", f_name(rs2),
      static_cast<signed_reg_t>(sign_extend(imm12, 12)), abi_name_table[rs1]);
#endif
  exec_f<fsw>(cpu, jit, "fsw", rs1, rs2, imm12);
}

// Compressed loads & stores (C + F)

auto insn_c_flw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                reg_t const rd_p, reg_t const rs1_p, reg_t const c_uimm7)
    -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    c.flw {}, {}({})", f_name(rd_p), c_uimm7,
                                abi_name_table[rs1_p]);
#endif
  exec_f<c_flw, c_pc_increment>(cpu, jit, "c_flw", rd_p, rs1_p, c_uimm7);
}

auto insn_c_fsw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                reg_t const rs1_p, reg_t const rs2_p, reg_t const c_uimm7)
    -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    c.fsw {}, {}({})", f_name(rs2_p), c_uimm7,
                                abi_name_table[rs1_p]);
#endif
  exec_f<c_fsw, c_pc_increment>(cpu, jit, "c_fsw", rs1_p, rs2_p, c_uimm7);
}

auto insn_c_flwsp(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  reg_t const rd, reg_t const c_uimm8sp) -> void {
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    c.flwsp {}, {}(sp)", f_name(rd), c_uimm8sp);
#endif
  exec_f<c_flw, c_pc_increment>(cpu, jit, "c_flw", rd, reg_t{sp}, c_uimm8sp);
}

auto insn_c_fswsp(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  reg_t const c_rs2, reg_t const c_uimm8sp_s) -> void {
#ifdef PRINT_ASM
  cpu.asm_string +=
      std::format("    c.fswsp {}, {}(sp)", f_name(c_rs2), c_uimm8sp_s);
#endif
  exec_f<c_fsw, c_pc_increment>(cpu, jit, "c_fsw", reg_t{sp}, c_rs2,
                                c_uimm8sp_s);
}

// Opcodes MADD, MSUB, NMSUB, NMADD

auto insn_fmadd_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  reg_t const rd, reg_t const rs1, reg_t const rs2,
                  reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fmadd.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fmadd_s>(cpu, jit, "fmadd_s", rd, rs1, rs2, rs3, rm);
}

auto insn_fmsub_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  reg_t const rd, reg_t const rs1, reg_t const rs2,
                  reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fmsub.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fmsub_s>(cpu, jit, "fmsub_s", rd, rs1, rs2, rs3, rm);
}

auto insn_fnmadd_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   reg_t const rd, reg_t const rs1, reg_t const rs2,
                   reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fnmadd.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fnmadd_s>(cpu, jit, "fnmadd_s", rd, rs1, rs2, rs3, rm);
}

auto insn_fnmsub_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   reg_t const rd, reg_t const rs1, reg_t const rs2,
                   reg_t const rs3, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r4(cpu, "fnmsub.s", rd, rs1, rs2, rs3, rm);
#endif
  exec_f<fnmsub_s>(cpu, jit, "fnmsub_s", rd, rs1, rs2, rs3, rm);
}

// Opcode OP-FP

auto insn_fadd_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fadd.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<fadd_s>(cpu, jit, "fadd_s", rd, rs1, rs2, rm);
}

auto insn_fsub_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsub.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<fsub_s>(cpu, jit, "fsub_s", rd, rs1, rs2, rm);
}

auto insn_fmul_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmul.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<fmul_s>(cpu, jit, "fmul_s", rd, rs1, rs2, rm);
}

auto insn_fdiv_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fdiv.s", f_name(rd), f_name(rs1), f_name(rs2), rm_suffix(rm));
#endif
  exec_f<fdiv_s>(cpu, jit, "fdiv_s", rd, rs1, rs2, rm);
}

auto insn_fsqrt_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  reg_t const rd, reg_t const rs1, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsqrt.s", f_name(rd), f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fsqrt_s>(cpu, jit, "fsqrt_s", rd, rs1, rm);
}

auto insn_fmin_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmin.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fmin_s>(cpu, jit, "fmin_s", rd, rs1, rs2);
}

auto insn_fmax_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmax.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fmax_s>(cpu, jit, "fmax_s", rd, rs1, rs2);
}

auto insn_fsgnj_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsgnj.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fsgnj_s>(cpu, jit, "fsgnj_s", rd, rs1, rs2);
}

auto insn_fsgnjn_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsgnjn.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fsgnjn_s>(cpu, jit, "fsgnjn_s", rd, rs1, rs2);
}

auto insn_fsgnjx_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fsgnjx.s", f_name(rd), f_name(rs1), f_name(rs2));
#endif
  exec_f<fsgnjx_s>(cpu, jit, "fsgnjx_s", rd, rs1, rs2);
}

auto insn_fcvt_s_w(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   reg_t const rd, reg_t const rs1, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.w", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_s_w>(cpu, jit, "fcvt_s_w", rd, rs1, rm);
}

auto insn_fcvt_s_wu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    reg_t const rd, reg_t const rs1, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.s.wu", f_name(rd), abi_name_table[rs1], {}, rm_suffix(rm));
#endif
  exec_f<fcvt_s_wu>(cpu, jit, "fcvt_s_wu", rd, rs1, rm);
}

auto insn_fcvt_w_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   reg_t const rd, reg_t const rs1, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.w.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_w_s>(cpu, jit, "fcvt_w_s", rd, rs1, rm);
}

auto insn_fcvt_wu_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    reg_t const rd, reg_t const rs1, reg_t const rm) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fcvt.wu.s", abi_name_table[rd], f_name(rs1), {}, rm_suffix(rm));
#endif
  exec_f<fcvt_wu_s>(cpu, jit, "fcvt_wu_s", rd, rs1, rm);
}

auto insn_fmv_w_x(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  reg_t const rd, reg_t const rs1) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmv.w.x", f_name(rd), abi_name_table[rs1]);
#endif
  exec_f<fmv_w_x>(cpu, jit, "fmv_w_x", rd, rs1);
}

auto insn_fmv_x_w(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  reg_t const rd, reg_t const rs1) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fmv.x.w", abi_name_table[rd], f_name(rs1));
#endif
  exec_f<fmv_x_w>(cpu, jit, "fmv_x_w", rd, rs1);
}

auto insn_feq_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "feq.s", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<feq_s>(cpu, jit, "feq_s", rd, rs1, rs2);
}

auto insn_flt_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "flt.s", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<flt_s>(cpu, jit, "flt_s", rd, rs1, rs2);
}

auto insn_fle_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2) -> void {
#ifdef PRINT_ASM
  asm_r(cpu, "fle.s", abi_name_table[rd], f_name(rs1), f_name(rs2));
#endif
  exec_f<fle_s>(cpu, jit, "fle_s", rd, rs1, rs2);
}

auto insn_fclass_s(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   reg_t const rd, reg_t const rs1) -> void {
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
  reg_t new_value = old_value;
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

auto flw(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const imm12) -> void {
  auto const memory_address = cpu->read_reg(rs1) + sign_extend(imm12, 12);
  constexpr auto n_load_bytes = 4;
  MMU::mmu_read_to_freg(memory_address, cpu->freg_ptr(rd), n_load_bytes);
}

auto fsw(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const imm12)
    -> void {
  auto const memory_address = cpu->read_reg(rs1) + sign_extend(imm12, 12);
  constexpr auto n_store_bytes = 4;
  MMU::mmu_write(memory_address, cpu->freg_ptr(rs2), n_store_bytes);
}

auto c_flw(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const uimm)
    -> void {
  auto const memory_address = cpu->read_reg(rs1) + uimm;
  constexpr auto n_load_bytes = 4;
  MMU::mmu_read_to_freg(memory_address, cpu->freg_ptr(rd), n_load_bytes);
}

auto c_fsw(CPU *cpu, reg_t const rs1, reg_t const rs2, reg_t const uimm)
    -> void {
  auto const memory_address = cpu->read_reg(rs1) + uimm;
  constexpr auto n_store_bytes = 4;
  MMU::mmu_write(memory_address, cpu->freg_ptr(rs2), n_store_bytes);
}

auto fadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(
      rd, f32_add(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  accrue_flags(cpu);
}

auto fsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(
      rd, f32_sub(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  accrue_flags(cpu);
}

auto fmul_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(
      rd, f32_mul(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  accrue_flags(cpu);
}

auto fdiv_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(
      rd, f32_div(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  accrue_flags(cpu);
}

auto fsqrt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd, f32_sqrt(cpu->read_freg_f32(rs1)));
  accrue_flags(cpu);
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

// rs1 * rs2 + rs3
auto fmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd, f32_mulAdd(cpu->read_freg_f32(rs1),
                                     cpu->read_freg_f32(rs2),
                                     cpu->read_freg_f32(rs3)));
  accrue_flags(cpu);
}

// rs1 * rs2 - rs3
auto fmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd, f32_mulSub(cpu->read_freg_f32(rs1),
                                     cpu->read_freg_f32(rs2),
                                     cpu->read_freg_f32(rs3)));
  accrue_flags(cpu);
}

// -(rs1 * rs2) - rs3
auto fnmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd, f32_mulNAdd(cpu->read_freg_f32(rs1),
                                      cpu->read_freg_f32(rs2),
                                      cpu->read_freg_f32(rs3)));
  accrue_flags(cpu);
}

// -(rs1 * rs2) + rs3
auto fnmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void {
  set_rounding_mode(cpu, rm);
  cpu->write_freg_f32(rd, f32_mulNSub(cpu->read_freg_f32(rs1),
                                      cpu->read_freg_f32(rs2),
                                      cpu->read_freg_f32(rs3)));
  accrue_flags(cpu);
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

// freg -> reg
auto fmv_x_w(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_sreg_i32(rd, static_cast<int32_t>(cpu->read_freg_f32(rs1).v));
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
