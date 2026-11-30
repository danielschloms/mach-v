/**
 * @file
 * @author Daniel Schloms
 * @brief JIT imports of the F extension implementations (see
 * decoder/f_lib.hpp), translated through gccjit::WrappedInstruction.
 */

#pragma once

#ifndef INTERPRETED
#include <decoder/f_lib.hpp>
#include <jit/gccjit/wrapper.hpp>
#include <libgccjit.h>
#include <tuple>

namespace gccjit {

inline constexpr unsigned f_pc_increment = 4;
inline constexpr unsigned c_f_pc_increment = 2;

class JITLib_F {
private:
  template <auto F> using W = WrappedInstruction<F>;

  std::tuple<W<csr_float>, W<flw>, W<fsw>, W<c_flw>, W<c_fsw>, W<fadd_s>,
             W<fsub_s>, W<fmul_s>, W<fdiv_s>, W<fsqrt_s>, W<fmin_s>, W<fmax_s>,
             W<fmadd_s>, W<fmsub_s>, W<fnmadd_s>, W<fnmsub_s>, W<fcvt_s_w>,
             W<fcvt_s_wu>, W<fcvt_w_s>, W<fcvt_wu_s>, W<fsgnj_s>, W<fsgnjn_s>,
             W<fsgnjx_s>, W<fmv_w_x>, W<fmv_x_w>, W<feq_s>, W<flt_s>, W<fle_s>,
             W<fclass_s>>
      wrapped_;

public:
  /**
   * @brief Import all functions into @a context, which has to be the parent
   * context, before it is compiled.
   */
  explicit JITLib_F(gcc_jit_context *context)
      : wrapped_{
            W<csr_float>(context, "csr_float", f_pc_increment),
            W<flw>(context, "flw", f_pc_increment),
            W<fsw>(context, "fsw", f_pc_increment),
            W<c_flw>(context, "c_flw", c_f_pc_increment),
            W<c_fsw>(context, "c_fsw", c_f_pc_increment),
            W<fadd_s>(context, "fadd_s", f_pc_increment),
            W<fsub_s>(context, "fsub_s", f_pc_increment),
            W<fmul_s>(context, "fmul_s", f_pc_increment),
            W<fdiv_s>(context, "fdiv_s", f_pc_increment),
            W<fsqrt_s>(context, "fsqrt_s", f_pc_increment),
            W<fmin_s>(context, "fmin_s", f_pc_increment),
            W<fmax_s>(context, "fmax_s", f_pc_increment),
            W<fmadd_s>(context, "fmadd_s", f_pc_increment),
            W<fmsub_s>(context, "fmsub_s", f_pc_increment),
            W<fnmadd_s>(context, "fnmadd_s", f_pc_increment),
            W<fnmsub_s>(context, "fnmsub_s", f_pc_increment),
            W<fcvt_s_w>(context, "fcvt_s_w", f_pc_increment),
            W<fcvt_s_wu>(context, "fcvt_s_wu", f_pc_increment),
            W<fcvt_w_s>(context, "fcvt_w_s", f_pc_increment),
            W<fcvt_wu_s>(context, "fcvt_wu_s", f_pc_increment),
            W<fsgnj_s>(context, "fsgnj_s", f_pc_increment),
            W<fsgnjn_s>(context, "fsgnjn_s", f_pc_increment),
            W<fsgnjx_s>(context, "fsgnjx_s", f_pc_increment),
            W<fmv_w_x>(context, "fmv_w_x", f_pc_increment),
            W<fmv_x_w>(context, "fmv_x_w", f_pc_increment),
            W<feq_s>(context, "feq_s", f_pc_increment),
            W<flt_s>(context, "flt_s", f_pc_increment),
            W<fle_s>(context, "fle_s", f_pc_increment),
            W<fclass_s>(context, "fclass_s", f_pc_increment),
        } {}

  /// The wrapper of the F extension function F
  template <auto F> [[nodiscard]] auto get() const -> W<F> const & {
    return std::get<W<F>>(wrapped_);
  }
};

} // namespace gccjit
#endif
