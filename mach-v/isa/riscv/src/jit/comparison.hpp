/**
 * @file
 * @author Daniel Schloms
 * @brief Cmp as an operation of libgccjit.
 */

#pragma once

#include <architecture/operations.hpp>
#include <libgccjit.h>
#include <utility>

namespace isa {

/// The operation of @a cmp, for operands with its signedness (is_signed_cmp())
constexpr auto comparison(Cmp const cmp) -> gcc_jit_comparison {
  switch (cmp) {
  case Cmp::eq:
    return GCC_JIT_COMPARISON_EQ;
  case Cmp::ne:
    return GCC_JIT_COMPARISON_NE;
  case Cmp::lt:
  case Cmp::ltu:
    return GCC_JIT_COMPARISON_LT;
  case Cmp::ge:
  case Cmp::geu:
    return GCC_JIT_COMPARISON_GE;
  default:
    std::unreachable();
  }
}

} // namespace isa
