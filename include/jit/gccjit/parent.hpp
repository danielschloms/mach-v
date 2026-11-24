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
  gcc_jit_lvalue *jit_pc_lval = nullptr;
  gcc_jit_lvalue *jit_instruction_count_lval = nullptr;
  std::array<gcc_jit_lvalue *, 32> jit_reg_lvals{nullptr};
  gcc_jit_rvalue *jit_mem_base_ptr_rval = nullptr;
  gcc_jit_rvalue *jit_mem_base_reg_t_rval = nullptr;
  gcc_jit_rvalue *csrs_ptr_rval = nullptr;

  // Common constants
  gcc_jit_rvalue *jit_const_1_rval = nullptr;

  // Used types
  JITTypes types;

  // Imported functions
  JITImportedFunctions functions;

  JITParent() = delete;
  explicit JITParent(CPU &cpu);
};
#endif
} // namespace gccjit