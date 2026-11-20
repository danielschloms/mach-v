/**
 * @file
 */
#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/helpers.hpp>
#include <libgccjit.h>

namespace gccjit {

// --- Private globals ---

gcc_jit_function *jit_fun_fadd_s = nullptr;
gcc_jit_function *jit_fun_fclass_s = nullptr;
gcc_jit_function *jit_fun_fcvt_s_w = nullptr;
gcc_jit_function *jit_fun_fcvt_s_wu = nullptr;
gcc_jit_function *jit_fun_fcvt_w_s = nullptr;
gcc_jit_function *jit_fun_fcvt_wu_s = nullptr;
gcc_jit_function *jit_fun_fdiv_s = nullptr;
gcc_jit_function *jit_fun_feq_s = nullptr;
gcc_jit_function *jit_fun_fle_s = nullptr;
gcc_jit_function *jit_fun_flt_s = nullptr;
gcc_jit_function *jit_fun_flw = nullptr;
gcc_jit_function *jit_fun_fmadd_s = nullptr;
gcc_jit_function *jit_fun_fmax_s = nullptr;
gcc_jit_function *jit_fun_fmin_s = nullptr;
gcc_jit_function *jit_fun_fmsub_s = nullptr;
gcc_jit_function *jit_fun_fmul_s = nullptr;
gcc_jit_function *jit_fun_fmv_w_x = nullptr;
gcc_jit_function *jit_fun_fmv_x_w = nullptr;
gcc_jit_function *jit_fun_fnmadd_s = nullptr;
gcc_jit_function *jit_fun_fnmsub_s = nullptr;
gcc_jit_function *jit_fun_fsgnj_s = nullptr;
gcc_jit_function *jit_fun_fsgnjn_s = nullptr;
gcc_jit_function *jit_fun_fsgnjx_s = nullptr;
gcc_jit_function *jit_fun_fsqrt_s = nullptr;
gcc_jit_function *jit_fun_fsub_s = nullptr;
gcc_jit_function *jit_fun_fsw = nullptr;

constexpr auto pc_increment = 4;

// --- Public function definitions ---

auto jit_f_init(JITParent &parent) -> void {
  gcc_jit_param *param_rd_fadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fadd_s");
  gcc_jit_param *param_rs1_fadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fadd_s");
  gcc_jit_param *param_rs2_fadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fadd_s");
  gcc_jit_param *param_rm_fadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fadd_s");
  gcc_jit_param *param_cpu_ptr_fadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr");
  auto params_fadd_s =
      std::to_array({param_cpu_ptr_fadd_s, param_rd_fadd_s, param_rs1_fadd_s,
                     param_rs2_fadd_s, param_rm_fadd_s});
  jit_fun_fadd_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fadd_s", params_fadd_s.size(), params_fadd_s.data(), false);

  gcc_jit_param *param_rd_fclass_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fclass_s");
  gcc_jit_param *param_rs1_fclass_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fclass_s");
  gcc_jit_param *param_cpu_ptr_fclass_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fclass_s");
  auto params_fclass_s = std::to_array(
      {param_cpu_ptr_fclass_s, param_rd_fclass_s, param_rs1_fclass_s});
  jit_fun_fclass_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fclass_s", params_fclass_s.size(), params_fclass_s.data(), false);

  gcc_jit_param *param_rd_fcvt_s_w = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fcvt_s_w");
  gcc_jit_param *param_rs1_fcvt_s_w = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fcvt_s_w");
  gcc_jit_param *param_rm_fcvt_s_w = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fcvt_s_w");
  gcc_jit_param *param_cpu_ptr_fcvt_s_w = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fcvt_s_w");
  auto params_fcvt_s_w =
      std::to_array({param_cpu_ptr_fcvt_s_w, param_rd_fcvt_s_w,
                     param_rs1_fcvt_s_w, param_rm_fcvt_s_w});
  jit_fun_fcvt_s_w = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fcvt_s_w", params_fcvt_s_w.size(), params_fcvt_s_w.data(), false);

  gcc_jit_param *param_rd_fcvt_s_wu = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fcvt_s_wu");
  gcc_jit_param *param_rs1_fcvt_s_wu = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fcvt_s_wu");
  gcc_jit_param *param_rm_fcvt_s_wu = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fcvt_s_wu");
  gcc_jit_param *param_cpu_ptr_fcvt_s_wu = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fcvt_s_wu");
  auto params_fcvt_s_wu =
      std::to_array({param_cpu_ptr_fcvt_s_wu, param_rd_fcvt_s_wu,
                     param_rs1_fcvt_s_wu, param_rm_fcvt_s_wu});
  jit_fun_fcvt_s_wu = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fcvt_s_wu", params_fcvt_s_wu.size(), params_fcvt_s_wu.data(), false);

  gcc_jit_param *param_rd_fcvt_w_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fcvt_w_s");
  gcc_jit_param *param_rs1_fcvt_w_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fcvt_w_s");
  gcc_jit_param *param_rm_fcvt_w_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fcvt_w_s");
  gcc_jit_param *param_cpu_ptr_fcvt_w_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fcvt_w_s");
  auto params_fcvt_w_s =
      std::to_array({param_cpu_ptr_fcvt_w_s, param_rd_fcvt_w_s,
                     param_rs1_fcvt_w_s, param_rm_fcvt_w_s});
  jit_fun_fcvt_w_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fcvt_w_s", params_fcvt_w_s.size(), params_fcvt_w_s.data(), false);

  gcc_jit_param *param_rd_fcvt_wu_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fcvt_wu_s");
  gcc_jit_param *param_rs1_fcvt_wu_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fcvt_wu_s");
  gcc_jit_param *param_rm_fcvt_wu_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fcvt_wu_s");
  gcc_jit_param *param_cpu_ptr_fcvt_wu_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fcvt_wu_s");
  auto params_fcvt_wu_s =
      std::to_array({param_cpu_ptr_fcvt_wu_s, param_rd_fcvt_wu_s,
                     param_rs1_fcvt_wu_s, param_rm_fcvt_wu_s});
  jit_fun_fcvt_wu_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fcvt_wu_s", params_fcvt_wu_s.size(), params_fcvt_wu_s.data(), false);

  gcc_jit_param *param_rd_fdiv_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fdiv_s");
  gcc_jit_param *param_rs1_fdiv_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fdiv_s");
  gcc_jit_param *param_rs2_fdiv_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fdiv_s");
  gcc_jit_param *param_rm_fdiv_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fdiv_s");
  gcc_jit_param *param_cpu_ptr_fdiv_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fdiv_s");
  auto params_fdiv_s =
      std::to_array({param_cpu_ptr_fdiv_s, param_rd_fdiv_s, param_rs1_fdiv_s,
                     param_rs2_fdiv_s, param_rm_fdiv_s});
  jit_fun_fdiv_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fdiv_s", params_fdiv_s.size(), params_fdiv_s.data(), false);

  gcc_jit_param *param_rd_feq_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_feq_s");
  gcc_jit_param *param_rs1_feq_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_feq_s");
  gcc_jit_param *param_rs2_feq_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_feq_s");
  gcc_jit_param *param_cpu_ptr_feq_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_feq_s");
  auto params_feq_s = std::to_array(
      {param_cpu_ptr_feq_s, param_rd_feq_s, param_rs1_feq_s, param_rs2_feq_s});
  jit_fun_feq_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "feq_s", params_feq_s.size(), params_feq_s.data(), false);

  gcc_jit_param *param_rd_fle_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fle_s");
  gcc_jit_param *param_rs1_fle_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fle_s");
  gcc_jit_param *param_rs2_fle_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fle_s");
  gcc_jit_param *param_cpu_ptr_fle_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fle_s");
  auto params_fle_s = std::to_array(
      {param_cpu_ptr_fle_s, param_rd_fle_s, param_rs1_fle_s, param_rs2_fle_s});
  jit_fun_fle_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fle_s", params_fle_s.size(), params_fle_s.data(), false);

  gcc_jit_param *param_rd_flt_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_flt_s");
  gcc_jit_param *param_rs1_flt_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_flt_s");
  gcc_jit_param *param_rs2_flt_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_flt_s");
  gcc_jit_param *param_cpu_ptr_flt_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_flt_s");
  auto params_flt_s = std::to_array(
      {param_cpu_ptr_flt_s, param_rd_flt_s, param_rs1_flt_s, param_rs2_flt_s});
  jit_fun_flt_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "flt_s", params_flt_s.size(), params_flt_s.data(), false);

  gcc_jit_param *param_rd_fmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fmadd_s");
  gcc_jit_param *param_rs1_fmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fmadd_s");
  gcc_jit_param *param_rs2_fmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fmadd_s");
  gcc_jit_param *param_rs3_fmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs3_fmadd_s");
  gcc_jit_param *param_rm_fmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fmadd_s");
  gcc_jit_param *param_cpu_ptr_fmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fmadd_s");
  auto params_fmadd_s =
      std::to_array({param_cpu_ptr_fmadd_s, param_rd_fmadd_s, param_rs1_fmadd_s,
                     param_rs2_fmadd_s, param_rs3_fmadd_s, param_rm_fmadd_s});
  jit_fun_fmadd_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fmadd_s", params_fmadd_s.size(), params_fmadd_s.data(), false);

  gcc_jit_param *param_rd_fmax_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fmax_s");
  gcc_jit_param *param_rs1_fmax_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fmax_s");
  gcc_jit_param *param_rs2_fmax_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fmax_s");
  gcc_jit_param *param_cpu_ptr_fmax_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fmax_s");
  auto params_fmax_s = std::to_array({param_cpu_ptr_fmax_s, param_rd_fmax_s,
                                      param_rs1_fmax_s, param_rs2_fmax_s});
  jit_fun_fmax_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fmax_s", params_fmax_s.size(), params_fmax_s.data(), false);

  gcc_jit_param *param_rd_fmin_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fmin_s");
  gcc_jit_param *param_rs1_fmin_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fmin_s");
  gcc_jit_param *param_rs2_fmin_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fmin_s");
  gcc_jit_param *param_cpu_ptr_fmin_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fmin_s");
  auto params_fmin_s = std::to_array({param_cpu_ptr_fmin_s, param_rd_fmin_s,
                                      param_rs1_fmin_s, param_rs2_fmin_s});
  jit_fun_fmin_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fmin_s", params_fmin_s.size(), params_fmin_s.data(), false);

  gcc_jit_param *param_rd_fmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fmsub_s");
  gcc_jit_param *param_rs1_fmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fmsub_s");
  gcc_jit_param *param_rs2_fmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fmsub_s");
  gcc_jit_param *param_rs3_fmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs3_fmsub_s");
  gcc_jit_param *param_rm_fmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fmsub_s");
  gcc_jit_param *param_cpu_ptr_fmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fmsub_s");
  auto params_fmsub_s =
      std::to_array({param_cpu_ptr_fmsub_s, param_rd_fmsub_s, param_rs1_fmsub_s,
                     param_rs2_fmsub_s, param_rs3_fmsub_s, param_rm_fmsub_s});
  jit_fun_fmsub_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fmsub_s", params_fmsub_s.size(), params_fmsub_s.data(), false);

  gcc_jit_param *param_rd_fmul_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fmul_s");
  gcc_jit_param *param_rs1_fmul_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fmul_s");
  gcc_jit_param *param_rs2_fmul_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fmul_s");
  gcc_jit_param *param_rm_fmul_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fmul_s");
  gcc_jit_param *param_cpu_ptr_fmul_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fmul_s");
  auto params_fmul_s =
      std::to_array({param_cpu_ptr_fmul_s, param_rd_fmul_s, param_rs1_fmul_s,
                     param_rs2_fmul_s, param_rm_fmul_s});
  jit_fun_fmul_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fmul_s", params_fmul_s.size(), params_fmul_s.data(), false);

  gcc_jit_param *param_rd_fmv_w_x = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fmv_w_x");
  gcc_jit_param *param_rs1_fmv_w_x = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fmv_w_x");
  gcc_jit_param *param_cpu_ptr_fmv_w_x = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fmv_w_x");
  auto params_fmv_w_x = std::to_array(
      {param_cpu_ptr_fmv_w_x, param_rd_fmv_w_x, param_rs1_fmv_w_x});
  jit_fun_fmv_w_x = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fmv_w_x", params_fmv_w_x.size(), params_fmv_w_x.data(), false);

  gcc_jit_param *param_rd_fmv_x_w = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fmv_x_w");
  gcc_jit_param *param_rs1_fmv_x_w = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fmv_x_w");
  gcc_jit_param *param_cpu_ptr_fmv_x_w = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fmv_x_w");
  auto params_fmv_x_w = std::to_array(
      {param_cpu_ptr_fmv_x_w, param_rd_fmv_x_w, param_rs1_fmv_x_w});
  jit_fun_fmv_x_w = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fmv_x_w", params_fmv_x_w.size(), params_fmv_x_w.data(), false);

  gcc_jit_param *param_rd_fnmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fnmadd_s");
  gcc_jit_param *param_rs1_fnmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fnmadd_s");
  gcc_jit_param *param_rs2_fnmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fnmadd_s");
  gcc_jit_param *param_rs3_fnmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs3_fnmadd_s");
  gcc_jit_param *param_rm_fnmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fnmadd_s");
  gcc_jit_param *param_cpu_ptr_fnmadd_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fnmadd_s");
  auto params_fnmadd_s = std::to_array(
      {param_cpu_ptr_fnmadd_s, param_rd_fnmadd_s, param_rs1_fnmadd_s,
       param_rs2_fnmadd_s, param_rs3_fnmadd_s, param_rm_fnmadd_s});
  jit_fun_fnmadd_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fnmadd_s", params_fnmadd_s.size(), params_fnmadd_s.data(), false);

  gcc_jit_param *param_rd_fnmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fnmsub_s");
  gcc_jit_param *param_rs1_fnmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fnmsub_s");
  gcc_jit_param *param_rs2_fnmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fnmsub_s");
  gcc_jit_param *param_rs3_fnmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs3_fnmsub_s");
  gcc_jit_param *param_rm_fnmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fnmsub_s");
  gcc_jit_param *param_cpu_ptr_fnmsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fnmsub_s");
  auto params_fnmsub_s = std::to_array(
      {param_cpu_ptr_fnmsub_s, param_rd_fnmsub_s, param_rs1_fnmsub_s,
       param_rs2_fnmsub_s, param_rs3_fnmsub_s, param_rm_fnmsub_s});
  jit_fun_fnmsub_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fnmsub_s", params_fnmsub_s.size(), params_fnmsub_s.data(), false);

  gcc_jit_param *param_rd_fsgnj_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fsgnj_s");
  gcc_jit_param *param_rs1_fsgnj_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fsgnj_s");
  gcc_jit_param *param_rs2_fsgnj_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fsgnj_s");
  gcc_jit_param *param_cpu_ptr_fsgnj_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fsgnj_s");
  auto params_fsgnj_s = std::to_array({param_cpu_ptr_fsgnj_s, param_rd_fsgnj_s,
                                       param_rs1_fsgnj_s, param_rs2_fsgnj_s});
  jit_fun_fsgnj_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fsgnj_s", params_fsgnj_s.size(), params_fsgnj_s.data(), false);

  gcc_jit_param *param_rd_fsgnjn_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fsgnjn_s");
  gcc_jit_param *param_rs1_fsgnjn_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fsgnjn_s");
  gcc_jit_param *param_rs2_fsgnjn_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fsgnjn_s");
  gcc_jit_param *param_cpu_ptr_fsgnjn_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fsgnjn_s");
  auto params_fsgnjn_s =
      std::to_array({param_cpu_ptr_fsgnjn_s, param_rd_fsgnjn_s,
                     param_rs1_fsgnjn_s, param_rs2_fsgnjn_s});
  jit_fun_fsgnjn_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fsgnjn_s", params_fsgnjn_s.size(), params_fsgnjn_s.data(), false);

  gcc_jit_param *param_rd_fsgnjx_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fsgnjx_s");
  gcc_jit_param *param_rs1_fsgnjx_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fsgnjx_s");
  gcc_jit_param *param_rs2_fsgnjx_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fsgnjx_s");
  gcc_jit_param *param_cpu_ptr_fsgnjx_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fsgnjx_s");
  auto params_fsgnjx_s =
      std::to_array({param_cpu_ptr_fsgnjx_s, param_rd_fsgnjx_s,
                     param_rs1_fsgnjx_s, param_rs2_fsgnjx_s});
  jit_fun_fsgnjx_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fsgnjx_s", params_fsgnjx_s.size(), params_fsgnjx_s.data(), false);

  gcc_jit_param *param_rd_fsqrt_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fsqrt_s");
  gcc_jit_param *param_rs1_fsqrt_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fsqrt_s");
  gcc_jit_param *param_rm_fsqrt_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fsqrt_s");
  gcc_jit_param *param_cpu_ptr_fsqrt_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fsqrt_s");
  auto params_fsqrt_s = std::to_array({param_cpu_ptr_fsqrt_s, param_rd_fsqrt_s,
                                       param_rs1_fsqrt_s, param_rm_fsqrt_s});
  jit_fun_fsqrt_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fsqrt_s", params_fsqrt_s.size(), params_fsqrt_s.data(), false);

  gcc_jit_param *param_rd_fsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rd_fsub_s");
  gcc_jit_param *param_rs1_fsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs1_fsub_s");
  gcc_jit_param *param_rs2_fsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rs2_fsub_s");
  gcc_jit_param *param_rm_fsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.reg_type, "rm_fsub_s");
  gcc_jit_param *param_cpu_ptr_fsub_s = gcc_jit_context_new_param(
      parent.context, NULL, parent.types.void_ptr_type, "cpu_ptr_fsub_s");
  auto params_fsub_s =
      std::to_array({param_cpu_ptr_fsub_s, param_rd_fsub_s, param_rs1_fsub_s,
                     param_rs2_fsub_s, param_rm_fsub_s});
  jit_fun_fsub_s = gcc_jit_context_new_function(
      parent.context, NULL, GCC_JIT_FUNCTION_IMPORTED, parent.types.void_type,
      "fsub_s", params_fsub_s.size(), params_fsub_s.data(), false);
}

auto jit_fadd_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fadd_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params =
      std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval, rm_rval});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit_fun_fadd_s, params.size(),
                                                  params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fclass_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                  reg_t const rs1) -> void {
  auto *jit_block = prelude(jit, "fclass_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fclass_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fcvt_s_w(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fcvt_s_w");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rm_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fcvt_s_w,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fcvt_s_wu(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                   reg_t const rs1, reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fcvt_s_wu");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rm_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fcvt_s_wu,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fcvt_w_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fcvt_w_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rm_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fcvt_w_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fcvt_wu_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                   reg_t const rs1, reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fcvt_wu_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rm_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fcvt_wu_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fdiv_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fdiv_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params =
      std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval, rm_rval});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit_fun_fdiv_s, params.size(),
                                                  params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_feq_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const rs2) -> void {
  auto *jit_block = prelude(jit, "feq_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit_fun_feq_s, params.size(),
                                                  params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fle_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const rs2) -> void {
  auto *jit_block = prelude(jit, "fle_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit_fun_fle_s, params.size(),
                                                  params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_flt_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const rs2) -> void {
  auto *jit_block = prelude(jit, "flt_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit_fun_flt_s, params.size(),
                                                  params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fmadd_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rs3,
                 reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fmadd_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs3_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs3);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array(
      {cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval, rs3_rval, rm_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fmadd_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fmax_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2) -> void {
  auto *jit_block = prelude(jit, "fmax_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit_fun_fmax_s, params.size(),
                                                  params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fmin_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2) -> void {
  auto *jit_block = prelude(jit, "fmin_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit_fun_fmin_s, params.size(),
                                                  params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fmsub_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2, reg_t const rs3,
                 reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fmsub_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs3_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs3);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array(
      {cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval, rs3_rval, rm_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fmsub_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fmul_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fmul_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params =
      std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval, rm_rval});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit_fun_fmul_s, params.size(),
                                                  params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fmv_w_x(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                 reg_t const rs1) -> void {
  auto *jit_block = prelude(jit, "fmv_w_x");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fmv_w_x,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fmv_x_w(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                 reg_t const rs1) -> void {
  auto *jit_block = prelude(jit, "fmv_x_w");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fmv_x_w,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fnmadd_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rs2, reg_t const rs3,
                  reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fnmadd_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs3_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs3);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array(
      {cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval, rs3_rval, rm_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fnmadd_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fnmsub_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rs2, reg_t const rs3,
                  reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fnmsub_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs3_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs3);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array(
      {cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval, rs3_rval, rm_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fnmsub_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fsgnj_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2) -> void {
  auto *jit_block = prelude(jit, "fsgnj_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fsgnj_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fsgnjn_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rs2) -> void {
  auto *jit_block = prelude(jit, "fsgnjn_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fsgnjn_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fsgnjx_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                  reg_t const rs1, reg_t const rs2) -> void {
  auto *jit_block = prelude(jit, "fsgnjx_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fsgnjx_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fsqrt_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fsqrt_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params = std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rm_rval});
  gcc_jit_block_add_eval(
      jit_block, NULL,
      gcc_jit_context_new_call(jit.context, NULL, jit_fun_fsqrt_s,
                               params.size(), params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}

auto jit_fsub_s(CPU *cpu, [[maybe_unused]] GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2, reg_t const rm) -> void {
  auto *jit_block = prelude(jit, "fsub_s");
  auto *cpu_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->types.void_ptr_type, cpu);
  auto *rm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rm);
  auto *rs2_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs2);
  auto *rs1_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rs1);
  auto *rd_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, rd);
  auto params =
      std::to_array({cpu_ptr_rval, rd_rval, rs1_rval, rs2_rval, rm_rval});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit_fun_fsub_s, params.size(),
                                                  params.data()));
  jit_increment_pc(jit, *cpu, jit_block, pc_increment);
  postlude(jit, *cpu, jit_block);
}
} // namespace gccjit