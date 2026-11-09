#pragma once
#ifndef INTERPRETED
#include <decoder/f_lib.hpp>
#include <jit/wrapper.hpp>

#define F_PC_INCREMENT 4

struct JITLib_F {
  WrappedInstruction<fadd_s> wrapped_fadd_s;
  WrappedInstruction<fclass_s> wrapped_fclass_s;
  WrappedInstruction<fcvt_s_w> wrapped_fcvt_s_w;
  WrappedInstruction<fcvt_s_wu> wrapped_fcvt_s_wu;
  WrappedInstruction<fcvt_w_s> wrapped_fcvt_w_s;
  WrappedInstruction<fcvt_wu_s> wrapped_fcvt_wu_s;
  WrappedInstruction<fdiv_s> wrapped_fdiv_s;
  WrappedInstruction<feq_s> wrapped_feq_s;
  WrappedInstruction<fle_s> wrapped_fle_s;
  WrappedInstruction<flt_s> wrapped_flt_s;
  WrappedInstruction<fmadd_s> wrapped_fmadd_s;
  WrappedInstruction<fmax_s> wrapped_fmax_s;
  WrappedInstruction<fmin_s> wrapped_fmin_s;
  WrappedInstruction<fmsub_s> wrapped_fmsub_s;
  WrappedInstruction<fmul_s> wrapped_fmul_s;
  WrappedInstruction<fmv_w_x> wrapped_fmv_w_x;
  WrappedInstruction<fmv_x_w> wrapped_fmv_x_w;
  WrappedInstruction<fnmadd_s> wrapped_fnmadd_s;
  WrappedInstruction<fnmsub_s> wrapped_fnmsub_s;
  WrappedInstruction<fsgnj_s> wrapped_fsgnj_s;
  WrappedInstruction<fsgnjn_s> wrapped_fsgnjn_s;
  WrappedInstruction<fsgnjx_s> wrapped_fsgnjx_s;
  WrappedInstruction<fsqrt_s> wrapped_fsqrt_s;
  WrappedInstruction<fsub_s> wrapped_fsub_s;

  explicit JITLib_F(gcc_jit_context *context)
      : wrapped_fadd_s(context, "fadd_s", F_PC_INCREMENT),
        wrapped_fclass_s(context, "fclass_s", F_PC_INCREMENT),
        wrapped_fcvt_s_w(context, "fcvt_s_w", F_PC_INCREMENT),
        wrapped_fcvt_s_wu(context, "fcvt_s_wu", F_PC_INCREMENT),
        wrapped_fcvt_w_s(context, "fcvt_w_s", F_PC_INCREMENT),
        wrapped_fcvt_wu_s(context, "fcvt_wu_s", F_PC_INCREMENT),
        wrapped_fdiv_s(context, "fdiv_s", F_PC_INCREMENT),
        wrapped_feq_s(context, "feq_s", F_PC_INCREMENT),
        wrapped_fle_s(context, "fle_s", F_PC_INCREMENT),
        wrapped_flt_s(context, "flt_s", F_PC_INCREMENT),
        wrapped_fmadd_s(context, "fmadd_s", F_PC_INCREMENT),
        wrapped_fmax_s(context, "fmax_s", F_PC_INCREMENT),
        wrapped_fmin_s(context, "fmin_s", F_PC_INCREMENT),
        wrapped_fmsub_s(context, "fmsub_s", F_PC_INCREMENT),
        wrapped_fmul_s(context, "fmul_s", F_PC_INCREMENT),
        wrapped_fmv_w_x(context, "fmv_w_x", F_PC_INCREMENT),
        wrapped_fmv_x_w(context, "fmv_x_w", F_PC_INCREMENT),
        wrapped_fnmadd_s(context, "fnmadd_s", F_PC_INCREMENT),
        wrapped_fnmsub_s(context, "fnmsub_s", F_PC_INCREMENT),
        wrapped_fsgnj_s(context, "fsgnj_s", F_PC_INCREMENT),
        wrapped_fsgnjn_s(context, "fsgnjn_s", F_PC_INCREMENT),
        wrapped_fsgnjx_s(context, "fsgnjx_s", F_PC_INCREMENT),
        wrapped_fsqrt_s(context, "fsqrt_s", F_PC_INCREMENT),
        wrapped_fsub_s(context, "fsub_s", F_PC_INCREMENT) {}
};
#endif