/**
 * @file
 * @author Daniel Schloms
 * @brief The parent libgccjit context: options, types and imported functions
 * shared by all batch contexts.
 */

#pragma once

#include <array>
#include <cpu/cpu.hpp>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>

namespace gccjit {

#ifdef INTERPRETED
class JITParent {
public:
  explicit JITParent([[maybe_unused]] CPU &cpu,
                     [[maybe_unused]] int opt_level = 2) {}
};
#else
class JITParent {
public:
  // Optimization level (0-3) of the parent context and all block contexts
  int opt_level = 2;

  // Parent context & result
  gcc_jit_context *context = nullptr;
  gcc_jit_result *result = nullptr;

  // CPU lvals & rvals
  gcc_jit_lvalue *pc_lval = nullptr;
  gcc_jit_lvalue *icount_lval = nullptr;
  gcc_jit_rvalue *mem_base_ptr_rval = nullptr;
  gcc_jit_rvalue *mem_base_reg_t_rval = nullptr;
  gcc_jit_rvalue *csrs_ptr_rval = nullptr;

  // Memory ranges that JIT code may access directly
  MMU::DirectAccessRanges direct_ranges;

  // Common constants
  gcc_jit_rvalue *const_1_rval = nullptr;

  // Used types
  JITTypes types;

  // Imported functions
  JITImportedFunctions functions;

  JITParent() = delete;
  explicit JITParent(CPU &cpu, int opt_level = 2);
};
#endif
} // namespace gccjit