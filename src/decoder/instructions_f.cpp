#include "softfloat.h"
#include <cpu/cpu.hpp>
#include <jit/jit.hpp>

// --- Private globals ---

constexpr auto pc_increment = 4;

// --- Private function declarations ---

// --- Public function definitions ---

auto insn_fadd_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {
  softfloat_roundingMode = rm;
}

auto insn_fclass_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                   reg_t const rs1) -> void {}

auto insn_fcvt_s_w(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                   reg_t const rs1, reg_t const rm) -> void {}

auto insn_fcvt_s_wu(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                    reg_t const rs1, reg_t const rm) -> void {}

auto insn_fcvt_w_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                   reg_t const rs1, reg_t const rm) -> void {}

auto insn_fcvt_wu_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                    reg_t const rs1, reg_t const rm) -> void {}

auto insn_fdiv_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {}

auto insn_feq_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2) -> void {}

auto insn_fle_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2) -> void {}

auto insn_flt_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2) -> void {}

auto insn_flw(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const imm12) -> void {}

auto insn_fmadd_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rs2, reg_t const rs3,
                  reg_t const rm) -> void {}

auto insn_fmax_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2) -> void {}

auto insn_fmin_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2) -> void {}

auto insn_fmsub_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rs2, reg_t const rs3,
                  reg_t const rm) -> void {}

auto insn_fmul_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {}

auto insn_fmv_w_x(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                  reg_t const rs1) -> void {}

auto insn_fmv_x_w(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                  reg_t const rs1) -> void {}

auto insn_fnmadd_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                   reg_t const rs1, reg_t const rs2, reg_t const rs3,
                   reg_t const rm) -> void {}

auto insn_fnmsub_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                   reg_t const rs1, reg_t const rs2, reg_t const rs3,
                   reg_t const rm) -> void {}

auto insn_fsgnj_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rs2) -> void {}

auto insn_fsgnjn_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                   reg_t const rs1, reg_t const rs2) -> void {}

auto insn_fsgnjx_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                   reg_t const rs1, reg_t const rs2) -> void {}

auto insn_fsqrt_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rm) -> void {}

auto insn_fsub_s(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {}

auto insn_fsw(CPU &cpu, [[maybe_unused]] JIT &jit, reg_t const rs1,
              reg_t const rs2, reg_t const imm12) -> void {}
