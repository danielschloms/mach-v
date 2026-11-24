/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides relevant structs for JIT compilation and
 * execution of translated instructions.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <array>
#include <chrono>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <print>
#include <string>
#include <vector>

namespace gccjit {

static constexpr auto block_vector_reserve = 20;
#ifdef INTERPRETED
class JITParent {
public:
  explicit JITParent([[maybe_unused]] CPU &cpu) {}
};

class GCCJIT {
public:
  GCCJIT([[maybe_unused]] size_t const index,
         [[maybe_unused]] JITParent const *parent) {}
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
  std::array<gcc_jit_lvalue *, n_registers> jit_reg_lvals{nullptr};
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

class GCCJIT {
private:
  gcc_jit_block *return_block = nullptr;

  auto tb_end_block(gcc_jit_block *block) -> void {
    for (size_t i = 0; i < 32; ++i) {
      if (!dirty[i]) {
        continue;
      }
      gcc_jit_block_add_assignment(block, nullptr, reg_lval(i), greg_rval(i));
    }
    gcc_jit_block_add_assignment_op(
        block, nullptr, parent->jit_instruction_count_lval,
        GCC_JIT_BINARY_OP_PLUS, gcc_jit_lvalue_as_rvalue(icount));
  }

  auto get_return_block() -> gcc_jit_block * {
    if (return_block == nullptr) {
      return_block = gcc_jit_function_new_block(function, "return");
      tb_end_block(return_block);
      gcc_jit_block_end_with_void_return(return_block, nullptr);
    }
    return return_block;
  }

  /**
   * @brief Handle self chaining of branch blocks
   * @returns true if there is a self chain, either taken or not taken, false if
   * not
   */
  auto handle_branch_chaining(BlockInfo const &block_info) -> bool;

public:
  bool initialized = false;
  bool done = false;
  bool has_branches = false;
  bool last_rel = false;
  reg_t last_rel_next_pc = 0;

  JITParent const *parent;
  std::string name;
  size_t index;

  std::vector<BlockInfo> block_vector;
  std::vector<gcc_jit_case *> case_vector;

  gcc_jit_param *pc_param = nullptr;
  gcc_jit_context *context = nullptr;
  gcc_jit_function *function = nullptr;
  gcc_jit_block *jump_block = nullptr;

  gcc_jit_lvalue *icount = nullptr;
  // gcc_jit_context_new_rvalue_from_long(context, parent->types.u64_type, 0);
  std::array<gcc_jit_lvalue *, 32> guest_regs{nullptr};
  std::array<bool, 32> dirty{false};
  std::array<bool, 32> initial_required{false};

  GCCJIT() = delete;
  GCCJIT(GCCJIT const &) = delete;
  auto operator=(GCCJIT const &) -> GCCJIT & = delete;
  GCCJIT(GCCJIT &&) = default;
  auto operator=(GCCJIT &&) -> GCCJIT & = default;
  ~GCCJIT() = default;

  GCCJIT(size_t const index, JITParent const *parent)
      : parent(parent), name(std::string("bf_") + std::to_string(index)),
        index(index),
        context(gcc_jit_context_new_child_context(parent->context)) {

    block_vector.reserve(block_vector_reserve);
    case_vector.reserve(block_vector_reserve);

    // Set O3 optimization level
    gcc_jit_context_set_int_option(context,
                                   GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL, 3);

    // Create instruction block function
    pc_param = gcc_jit_context_new_param(context, nullptr,
                                         parent->types.reg_type, "PC");

    // NOLINTBEGIN(cppcoreguidelines-prefer-member-initializer)
    function = gcc_jit_context_new_function(
        context, nullptr, GCC_JIT_FUNCTION_EXPORTED, parent->types.void_type,
        name.c_str(), 1, &pc_param, 0);

    jump_block = gcc_jit_function_new_block(function, "jump_block");
    // NOLINTEND(cppcoreguidelines-prefer-member-initializer)

    // Jump block loads CPU registers into local registers
    // TODO: lazy load!
    for (size_t i = 0; i < 32; ++i) {
      guest_regs[i] =
          gcc_jit_function_new_temp(function, nullptr, parent->types.reg_type);
    }
    icount =
        gcc_jit_function_new_temp(function, nullptr, parent->types.u64_type);
  }

  auto compile() -> InstructionBlock;

  [[nodiscard]] constexpr auto pc_lval() const -> gcc_jit_lvalue * {
    return parent->jit_pc_lval;
  }

  [[nodiscard]] constexpr auto pc_rval() const -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(parent->jit_pc_lval);
  }

  [[nodiscard]] constexpr auto reg_lval(unsigned const reg) const
      -> gcc_jit_lvalue * {
    return parent->jit_reg_lvals[reg];
  }

  [[nodiscard]] constexpr auto reg_rval(unsigned const reg) const
      -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(parent->jit_reg_lvals[reg]);
  }

  [[nodiscard]] constexpr auto greg_lval(unsigned const reg) const
      -> gcc_jit_lvalue * {
    return guest_regs[reg];
  }

  [[nodiscard]] constexpr auto greg_rval(unsigned const reg) const
      -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(guest_regs[reg]);
  }

  [[nodiscard]] constexpr auto csr_lval(unsigned const csr) const
      -> gcc_jit_lvalue * {
    auto *index_rval = gcc_jit_context_new_rvalue_from_long(
        context, parent->types.reg_type, csr);
    return gcc_jit_context_new_array_access(context, nullptr,
                                            parent->csrs_ptr_rval, index_rval);
  }

  [[nodiscard]] constexpr auto csr_rval(unsigned const csr) const
      -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(csr_lval(csr));
  }

  [[nodiscard]] constexpr auto cond_signed_reg_rval(unsigned const reg,
                                                    bool const is_signed) const
      -> gcc_jit_rvalue * {
    auto *rval = gcc_jit_lvalue_as_rvalue(parent->jit_reg_lvals[reg]);
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  [[nodiscard]] constexpr auto cond_signed_greg_rval(unsigned const reg,
                                                     bool const is_signed) const
      -> gcc_jit_rvalue * {
    auto *rval = gcc_jit_lvalue_as_rvalue(guest_regs[reg]);
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  [[nodiscard]] constexpr auto to_64_t(gcc_jit_rvalue *rval,
                                       bool const is_signed) const
      -> gcc_jit_rvalue * {
    return is_signed ? gcc_jit_context_new_cast(context, nullptr, rval,
                                                parent->types.i64_type)
                     : gcc_jit_context_new_cast(context, nullptr, rval,
                                                parent->types.u64_type);
  }

  [[nodiscard]] constexpr auto
  to_signed_reg_t_bitcast(gcc_jit_rvalue *rval) const -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, nullptr, rval,
                                       parent->types.signed_reg_type);
  }

  [[nodiscard]] constexpr auto to_reg_t_bitcast(gcc_jit_rvalue *rval) const
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, nullptr, rval,
                                       parent->types.reg_type);
  }

  [[nodiscard]] constexpr auto to_reg_t(gcc_jit_rvalue *rval) const
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_cast(context, nullptr, rval,
                                    parent->types.reg_type);
  }

  [[nodiscard]] constexpr auto to_cond_signed_reg_t(gcc_jit_rvalue *rval,
                                                    bool const is_signed) const
      -> gcc_jit_rvalue * {
    return is_signed ? gcc_jit_context_new_cast(context, nullptr, rval,
                                                parent->types.signed_reg_type)
                     : gcc_jit_context_new_cast(context, nullptr, rval,
                                                parent->types.reg_type);
  }

  [[nodiscard]] constexpr auto to_signed_reg_t(gcc_jit_rvalue *rval) const
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_cast(context, nullptr, rval,
                                    parent->types.signed_reg_type);
  }

  [[nodiscard]] constexpr auto cond_signed_reg_t(bool const is_signed) const
      -> gcc_jit_type * {
    return is_signed ? parent->types.signed_reg_type : parent->types.reg_type;
  }

  [[nodiscard]] constexpr auto imm_rval(reg_t const imm,
                                        bool const is_signed) const
      -> gcc_jit_rvalue * {
    // TODO: not all rvals are reg_t, could do with more specialization
    auto *rval = gcc_jit_context_new_rvalue_from_long(
        context, parent->types.reg_type, imm);
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  // --- Instruction translation ---
};
#endif
} // namespace gccjit