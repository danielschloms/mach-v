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
/**
 * @brief The parent libgccjit context. Batch contexts are its children and use
 * its types, functions and constants.
 */
class JITParent {
public:
  int opt_level = 2; ///< Optimization level (0-3) of all contexts

  gcc_jit_context *context = nullptr; ///< The parent context
  gcc_jit_result *result = nullptr;   ///< Its compiled result

  /// @name Simulator state, as constant addresses
  ///@{
  gcc_jit_lvalue *pc_lval = nullptr;
  gcc_jit_lvalue *icount_lval = nullptr;
  gcc_jit_lvalue *reservation_valid_lval = nullptr;
  gcc_jit_lvalue *reservation_address_lval = nullptr;
  gcc_jit_rvalue *mem_base_ptr_rval = nullptr;
  gcc_jit_rvalue *mem_base_reg_t_rval = nullptr;
  gcc_jit_rvalue *csrs_ptr_rval = nullptr;
  ///@}

  /// Memory that translated code may access directly
  MMU::DirectAccessRanges direct_ranges;

  gcc_jit_rvalue *const_1_rval = nullptr; ///< The uint64_t constant 1

  JITTypes types;                 ///< Types
  JITImportedFunctions functions; ///< Imported functions

  /// The compiled blocks, filled by the DBT. Translated code contains its
  /// address.
  EntryTable *entry_table;

  JITParent() = delete;
  /// Create and compile the parent context for @a cpu. @a table has to live as
  /// long as translated code runs.
  JITParent(CPU &cpu, EntryTable &table, int opt_level = 2);
};
#endif
} // namespace gccjit