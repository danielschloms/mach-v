#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>

// Inner F instructions, used for interpreted & JIT mode
auto fadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
auto fclass_s(CPU *cpu, reg_t const rd, reg_t const rs1) -> void;
// int -> f
auto fcvt_s_w(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;
auto fcvt_s_wu(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;
// f -> int
auto fcvt_w_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;
auto fcvt_wu_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm)
    -> void;
auto fdiv_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
auto feq_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto fle_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto flt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto fmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void;
auto fmax_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto fmin_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void;
auto fmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
             reg_t const rs3, reg_t const rm) -> void;
auto fmul_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;
// reg -> freg
auto fmv_w_x(CPU *cpu, reg_t const rd, reg_t const rs1) -> void;
// freg -> reg
auto fmv_x_w(CPU *cpu, reg_t const rd, reg_t const rs1) -> void;
auto fnmadd_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void;
auto fnmsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
              reg_t const rs3, reg_t const rm) -> void;
auto fsgnj_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void;
auto fsgnjn_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void;
auto fsgnjx_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2)
    -> void;
auto fsqrt_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rm) -> void;
auto fsub_s(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2,
            reg_t const rm) -> void;