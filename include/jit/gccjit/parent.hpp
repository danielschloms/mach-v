#pragma once

#include <array>
#include <cpu/cpu.hpp>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>

namespace gccjit {

#ifdef INTERPRETED
class JITParent {
public:
  explicit JITParent([[maybe_unused]] CPU &cpu) {}
};
#else
class JITParent {
public:
  // Parent context & result
  gcc_jit_context *context = nullptr;
  gcc_jit_result *result = nullptr;

  // CPU lvals & rvals
  gcc_jit_lvalue *pc_lval = nullptr;
  gcc_jit_lvalue *icount_lval = nullptr;
  std::array<gcc_jit_lvalue *, 32> reg_lvals{nullptr};
  gcc_jit_rvalue *mem_base_ptr_rval = nullptr;
  gcc_jit_rvalue *mem_base_reg_t_rval = nullptr;
  gcc_jit_rvalue *csrs_ptr_rval = nullptr;

  // Common constants
  gcc_jit_rvalue *const_1_rval = nullptr;

  // Used types
  JITTypes types;

  // Imported functions
  JITImportedFunctions functions;

  JITParent() = delete;
  explicit JITParent(CPU &cpu);
};
#endif
} // namespace gccjit