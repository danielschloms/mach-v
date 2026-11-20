extern "C" {
#include "softfloat.h"
#include "softfloat_patches.h"
}
#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <decoder/f_lib.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/wrapper.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>

// --- Private globals ---

constexpr auto pc_increment = 4;

// --- Private function declarations ---

inline auto to_softfloat_rm(CPU const *cpu, uint8_t const rm) -> uint8_t {
  switch (rm) {
  case rm_rne:
  case rm_rtz:
  case rm_rdn:
  case rm_rup:
  case rm_rmm:
    // Same as softfloat
    return rm;
  case rm_dyn:
    return cpu->csrs[frm];
  default:
    // Reserved
    // TODO: error handling
    return 0;
  }
}

inline auto to_softfloat_rm(CPU const &cpu, uint8_t const rm) -> uint8_t {
  switch (rm) {
  case rm_rne:
  case rm_rtz:
  case rm_rdn:
  case rm_rup:
  case rm_rmm:
    // Same as softfloat
    return rm;
  case rm_dyn:
    return cpu.csrs[frm];
  default:
    // Reserved
    // TODO: error handling
    return 0;
  }
}

// --- Public function definitions ---

auto insn_fadd_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
                 reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd,
                     f32_add(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2)));
#ifndef INTERPRETED

#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_fclass_s(CPU &cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu.write_reg(rd, f32_classify(cpu.read_freg_f32(rs1)));
  cpu.write_pc_rel(pc_increment);
}

// int -> f
auto insn_fcvt_s_w(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd, i32_to_f32(cpu.read_reg(rs1)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fcvt_s_wu(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd, ui32_to_f32(cpu.read_reg(rs1)));
  cpu.write_pc_rel(pc_increment);
}

// f -> int
auto insn_fcvt_w_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  cpu.write_sreg_i32(
      rd, f32_to_i32(cpu.read_freg_f32(rs1), to_softfloat_rm(cpu, rm), true));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fcvt_wu_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  cpu.write_reg(
      rd, f32_to_ui32(cpu.read_freg_f32(rs1), to_softfloat_rm(cpu, rm), true));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fdiv_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
                 reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd,
                     f32_div(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_feq_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu.write_reg(rd, static_cast<reg_t>(f32_eq(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2))));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fle_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu.write_reg(rd, static_cast<reg_t>(f32_le(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2))));
  cpu.write_pc_rel(pc_increment);
}

auto insn_flt_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu.write_reg(rd, static_cast<reg_t>(f32_lt(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2))));
  cpu.write_pc_rel(pc_increment);
}

auto insn_flw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_load_bytes = 4;
  MMU::mmu_read_to_freg(memory_address, cpu.freg_ptr(rd), n_load_bytes);
#ifndef INTERPRETED
  // jit_load(jit, cpu, rd, rs1, simm, n_load_bytes, pc_increment, true);
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_fmadd_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
                  reg_t const rs3, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd,
                     f32_mulAdd(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2),
                                cpu.read_freg_f32(rs3)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fmax_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  auto const f1 = cpu.read_freg_f32(rs1);
  auto const f2 = cpu.read_freg_f32(rs2);
  if (f32_le(f1, f2)) {
    cpu.write_freg_f32(rd, f2);
  } else {
    cpu.write_freg_f32(rd, f1);
  }
  cpu.write_pc_rel(pc_increment);
}

auto insn_fmin_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  auto const f1 = cpu.read_freg_f32(rs1);
  auto const f2 = cpu.read_freg_f32(rs2);
  if (f32_le(f1, f2)) {
    cpu.write_freg_f32(rd, f1);
  } else {
    cpu.write_freg_f32(rd, f2);
  }
  cpu.write_pc_rel(pc_increment);
}

auto insn_fmsub_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
                  reg_t const rs3, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd,
                     f32_mulSub(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2),
                                cpu.read_freg_f32(rs3)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fmul_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
                 reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd,
                     f32_mul(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2)));
  cpu.write_pc_rel(pc_increment);
}

// reg -> freg
auto insn_fmv_w_x(CPU &cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu.write_freg_f32(rd,
                     float32_t{.v = static_cast<uint32_t>(cpu.read_reg(rs1))});
  cpu.write_pc_rel(pc_increment);
}

// freg -> reg
auto insn_fmv_x_w(CPU &cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu.write_sreg_i32(rd, cpu.read_freg_f32(rs1).v);
  cpu.write_pc_rel(pc_increment);
}

auto insn_fnmadd_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
                   reg_t const rs3, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd,
                     f32_mulNAdd(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2),
                                 cpu.read_freg_f32(rs3)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fnmsub_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
                   reg_t const rs3, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd,
                     f32_mulNSub(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2),
                                 cpu.read_freg_f32(rs3)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fsgnj_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu.write_freg_f32(rd,
                     f32_sgnj(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fsgnjn_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu.write_freg_f32(rd,
                     f32_sgnjn(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fsgnjx_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu.write_freg_f32(rd,
                     f32_sgnjx(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fsqrt_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd, f32_sqrt(cpu.read_freg_f32(rs1)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fsub_s(CPU &cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
                 reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu.write_freg_f32(rd,
                     f32_sub(cpu.read_freg_f32(rs1), cpu.read_freg_f32(rs2)));
  cpu.write_pc_rel(pc_increment);
}

auto insn_fsw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rs1,
              reg_t const rs2, reg_t const imm12) -> void {
  auto const rs1_val = cpu.read_reg(rs1);
  auto const simm = sign_extend(imm12, 12);
  auto const memory_address = rs1_val + simm;
  constexpr auto n_store_bytes = 4;
  MMU::mmu_write(memory_address, cpu.freg_ptr(rs2), n_store_bytes);
#ifndef INTERPRETED
  // jit_store(jit, cpu, rs2, rs1, simm, n_store_bytes, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}

// --- Private function definitions ---

// Inner F instructions, used for interpreted & JIT mode
auto fadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(
      rd, f32_add(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  cpu->write_pc_rel(pc_increment);
}

auto fclass_s(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_reg(rd, f32_classify(cpu->read_freg_f32(rs1)));
  cpu->write_pc_rel(pc_increment);
}

// int -> f
auto fcvt_s_w(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(rd, i32_to_f32(cpu->read_reg(rs1)));
  cpu->write_pc_rel(pc_increment);
}

auto fcvt_s_wu(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(rd, ui32_to_f32(cpu->read_reg(rs1)));
  cpu->write_pc_rel(pc_increment);
}

// f -> int
auto fcvt_w_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  cpu->write_sreg_i32(
      rd, f32_to_i32(cpu->read_freg_f32(rs1), to_softfloat_rm(cpu, rm), true));
  cpu->write_pc_rel(pc_increment);
}

auto fcvt_wu_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  cpu->write_reg(
      rd, f32_to_ui32(cpu->read_freg_f32(rs1), to_softfloat_rm(cpu, rm), true));
  cpu->write_pc_rel(pc_increment);
}

auto fdiv_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(
      rd, f32_div(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  cpu->write_pc_rel(pc_increment);
}

auto feq_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  cpu->write_reg(rd, static_cast<reg_t>(f32_eq(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2))));
  cpu->write_pc_rel(pc_increment);
}

auto fle_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  cpu->write_reg(rd, static_cast<reg_t>(f32_le(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2))));
  cpu->write_pc_rel(pc_increment);
}

auto flt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  cpu->write_reg(rd, static_cast<reg_t>(f32_lt(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2))));
  cpu->write_pc_rel(pc_increment);
}

auto fmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(rd, f32_mulAdd(cpu->read_freg_f32(rs1),
                                     cpu->read_freg_f32(rs2),
                                     cpu->read_freg_f32(rs3)));
  cpu->write_pc_rel(pc_increment);
}

auto fmax_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  auto const f1 = cpu->read_freg_f32(rs1);
  auto const f2 = cpu->read_freg_f32(rs2);
  if (f32_le(f1, f2)) {
    cpu->write_freg_f32(rd, f2);
  } else {
    cpu->write_freg_f32(rd, f1);
  }
  cpu->write_pc_rel(pc_increment);
}

auto fmin_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  auto const f1 = cpu->read_freg_f32(rs1);
  auto const f2 = cpu->read_freg_f32(rs2);
  if (f32_le(f1, f2)) {
    cpu->write_freg_f32(rd, f1);
  } else {
    cpu->write_freg_f32(rd, f2);
  }
  cpu->write_pc_rel(pc_increment);
}

auto fmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(rd, f32_mulSub(cpu->read_freg_f32(rs1),
                                     cpu->read_freg_f32(rs2),
                                     cpu->read_freg_f32(rs3)));
  cpu->write_pc_rel(pc_increment);
}

auto fmul_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(
      rd, f32_mul(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  cpu->write_pc_rel(pc_increment);
}

// reg -> freg
auto fmv_w_x(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_freg_f32(
      rd, float32_t{.v = static_cast<uint32_t>(cpu->read_reg(rs1))});
  cpu->write_pc_rel(pc_increment);
}

// freg -> reg
auto fmv_x_w(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  cpu->write_sreg_i32(rd, cpu->read_freg_f32(rs1).v);
  cpu->write_pc_rel(pc_increment);
}

auto fnmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(rd, f32_mulNAdd(cpu->read_freg_f32(rs1),
                                      cpu->read_freg_f32(rs2),
                                      cpu->read_freg_f32(rs3)));
  cpu->write_pc_rel(pc_increment);
}

auto fnmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(rd, f32_mulNSub(cpu->read_freg_f32(rs1),
                                      cpu->read_freg_f32(rs2),
                                      cpu->read_freg_f32(rs3)));
  cpu->write_pc_rel(pc_increment);
}

auto fsgnj_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_freg_f32(
      rd, f32_sgnj(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  cpu->write_pc_rel(pc_increment);
}

auto fsgnjn_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_freg_f32(
      rd, f32_sgnjn(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  cpu->write_pc_rel(pc_increment);
}

auto fsgnjx_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void {
  cpu->write_freg_f32(
      rd, f32_sgnjx(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  cpu->write_pc_rel(pc_increment);
}

auto fsqrt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(rd, f32_sqrt(cpu->read_freg_f32(rs1)));
  cpu->write_pc_rel(pc_increment);
}

auto fsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
  cpu->write_freg_f32(
      rd, f32_sub(cpu->read_freg_f32(rs1), cpu->read_freg_f32(rs2)));
  cpu->write_pc_rel(pc_increment);
}
