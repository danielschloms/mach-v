/**
 * @file
 * @author Daniel Schloms
 * @brief Arithmetic of the F and D extensions on the FPU of the host, where the
 * result and the exception flags are certain to be those of softfloat.
 */

#pragma once

#include "instructions_float_common.hpp"
#include <bit>
#include <cfloat>
#include <cmath>
#include <concepts>
#include <limits>
#include <type_traits>

namespace fpu {

/// The host computes float and double as in IEEE 754, without extra precision
inline constexpr bool host_is_ieee = std::numeric_limits<float>::is_iec559 &&
                                     std::numeric_limits<double>::is_iec559 &&
                                     FLT_EVAL_METHOD == 0;

/// The host rounds to nearest even. Reading its exception flags is too slow, so
/// inexact, which most operations raise, has to be set already.
inline auto can_use_host(CPU const *cpu, reg_t const rm) -> bool {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
  auto const inexact = (cpu->state.csrs[fcsr] & softfloat_flag_inexact) != 0;
  return host_is_ieee && inexact &&
         to_softfloat_rm(cpu, rm) == softfloat_round_near_even;
}

/// Whether an operation with this result can't have raised any flag other than
/// inexact. NaN and infinite operands, invalid operations, divisions by zero
/// and overflows give NaN or infinity. An underflow gives at most the smallest
/// normal number (if it is rounded up).
template <typename Host> auto only_inexact(Host const result) -> bool {
  auto const magnitude = std::fabs(result);
  return magnitude > std::numeric_limits<Host>::min() &&
         magnitude <= std::numeric_limits<Host>::max();
}

/// Square root on the host, as a HostOp of compute()
struct HostSqrt {
  template <typename Host> auto operator()(Host const value) const -> Host {
    return std::sqrt(value);
  }
};

/// The host has an instruction for the fused multiply-add. Without one,
/// std::fma computes it in software.
#if defined(__FMA__) || defined(__FP_FAST_FMA) || defined(__riscv_d)
inline constexpr bool host_has_fma = true;
#else
inline constexpr bool host_has_fma = false;
#endif

/// Fused multiply-add on the host, as a HostOp of compute(). Without an
/// instruction for it, the result is NaN, so that softfloat is used.
struct HostFma {
  template <typename Host>
  auto operator()(Host const lhs, Host const rhs, Host const addend) const
      -> Host {
    if constexpr (host_has_fma) {
      return std::fma(lhs, rhs, addend);
    } else {
      return std::numeric_limits<Host>::quiet_NaN();
    }
  }
};

/// Result of an operation, which is @a SoftOp in softfloat and @a HostOp on the
/// host. Accrues the exception flags.
template <auto SoftOp, typename HostOp, typename Soft>
auto compute(CPU *cpu, reg_t const rm, Soft const operand,
             std::same_as<Soft> auto const... others) -> Soft {
  if (can_use_host(cpu, rm)) [[likely]] {
    using Host = std::conditional_t<sizeof(Soft) == 4, float, double>;
    Host const result =
        HostOp{}(std::bit_cast<Host>(operand), std::bit_cast<Host>(others)...);
    if (only_inexact(result)) [[likely]] {
      return std::bit_cast<Soft>(result);
    }
  }
  set_rounding_mode(cpu, rm);
  auto const result = SoftOp(operand, others...);
  accrue_flags(cpu);
  return result;
}

/// Comparison, which is @a SoftOp in softfloat and @a HostOp on the host. Only
/// NaN operands raise a flag.
template <auto SoftOp, typename HostOp, typename Soft>
auto compare(CPU *cpu, Soft const lhs, Soft const rhs) -> reg_t {
  using Host = std::conditional_t<sizeof(Soft) == 4, float, double>;
  auto const host_lhs = std::bit_cast<Host>(lhs);
  auto const host_rhs = std::bit_cast<Host>(rhs);
  if (host_is_ieee && !std::isunordered(host_lhs, host_rhs)) [[likely]] {
    return static_cast<reg_t>(HostOp{}(host_lhs, host_rhs));
  }
  auto const result = static_cast<reg_t>(SoftOp(lhs, rhs));
  accrue_flags(cpu);
  return result;
}

} // namespace fpu
