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
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <string>
#include <vector>

using BlockFunction = void (*)(reg_t);

struct ChainInfo {
  bool end_branch = false;
  bool end_pc_rel_jump = false;
  bool has_chain = false;
  bool has_branch_chain = false;
  reg_t jump_target_pc = 0;
  size_t chain_id = 0;
  size_t branch_chain_id = 0;
};

struct InstructionBlock {
  // Whether the block has been compiled yet. Blocks are compiled lazily, when
  // they are first re-entered, so that cold blocks are never compiled.
  bool is_compiled = false;
  size_t id = 0;
  double comptime = 0.0;
  BlockFunction f;
  gcc_jit_result *jit_result;
  ChainInfo chain_info = ChainInfo{};
};

struct PrevBlockInfo {
  bool active_prev_block = false;
  size_t prev_block_id = 0;
};

static constexpr auto block_vector_reserve = 20;

struct BlockInfo {
  reg_t target_pc = 0;
  gcc_jit_block *block = nullptr;
  bool branch_block = false;
  bool initial_taken = false;
  reg_t taken_target = 0;
  reg_t not_taken_target = 0;
};

struct JITTypes {
  // Numeric types
  gcc_jit_type *void_type = nullptr;
  gcc_jit_type *bool_type = nullptr;
  gcc_jit_type *u8_type = nullptr;
  gcc_jit_type *u16_type = nullptr;
  gcc_jit_type *u32_type = nullptr;
  gcc_jit_type *u64_type = nullptr;
  gcc_jit_type *i64_type = nullptr;
  gcc_jit_type *uintptr_type = nullptr;
  gcc_jit_type *reg_type = nullptr;
  gcc_jit_type *signed_reg_type = nullptr;

  // Pointer types
  gcc_jit_type *reg_ptr_type = nullptr;
  gcc_jit_type *void_ptr_type = nullptr;
  gcc_jit_type *u8_ptr_type = nullptr;
  gcc_jit_type *u16_ptr_type = nullptr;
  gcc_jit_type *u32_ptr_type = nullptr;
  gcc_jit_type *u64_ptr_type = nullptr;
  gcc_jit_type *const_char_ptr_type = nullptr;
};

struct JITImportedFunctions {
  gcc_jit_function *jit_printf = nullptr;
  gcc_jit_function *jit_mmu_read_to_reg = nullptr;
  gcc_jit_function *jit_mmu_write = nullptr;
};

#ifdef INTERPRETED
struct JITParent {
  JITParent([[maybe_unused]] CPU &cpu) {}
};

struct JIT {
  JIT([[maybe_unused]] size_t const index,
      [[maybe_unused]] JITParent const *parent) {}
};
#else
struct JITParent {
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
  JITParent(CPU &cpu);
};

struct JIT {
private:
  /**
   * @brief Handle self chaining of branch blocks
   * @returns true if there is a self chain, either taken or not taken, false if
   * not
   */
  auto handle_branch_chaining(gcc_jit_block *return_block,
                              BlockInfo const &block_info) -> bool;

public:
  bool initialized = false;
  bool done = false;
  // bool end_branch = false;
  bool end_pc_rel_jump = false;
  bool has_branches = false;

  JITParent const *parent;
  std::string name;
  size_t index;

  std::vector<BlockInfo> block_vector{};
  std::vector<gcc_jit_case *> case_vector{};

  reg_t first_pc = 0;
  reg_t last_pc = 0;
  reg_t jump_target_pc = 0;

  gcc_jit_param *pc_param = nullptr;
  gcc_jit_context *context = nullptr;
  gcc_jit_function *function = nullptr;
  gcc_jit_block *jump_block = nullptr;

  JIT() = delete;
  JIT(JIT const &) = delete;
  JIT &operator=(JIT const &) = delete;
  JIT(JIT &&) = default;
  JIT &operator=(JIT &&) = default;

  // When compilation is deferred, these carry the fall-through chain to apply
  // to the block once it is compiled (populated in finish_block).
  bool pending_has_chain = false;
  size_t pending_chain_id = 0;

  JIT(size_t const index, JITParent const *parent)
      : parent(parent), name(std::string("bf_") + std::to_string(index)),
        index(index) {

    block_vector.reserve(block_vector_reserve);
    case_vector.reserve(block_vector_reserve);
    context = gcc_jit_context_new_child_context(parent->context);

    // Set O3 optimization level
    gcc_jit_context_set_int_option(context,
                                   GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL, 3);

    // gcc_jit_context_add_driver_option(context, "-march=native");
    // gcc_jit_context_add_driver_option(context, "-mtune=native");
    // gcc_jit_context_add_command_line_option(context, "-fomit-frame-pointer");
    // gcc_jit_context_add_command_line_option(context,
    // "-fno-semantic-interposition");
    // gcc_jit_context_add_command_line_option(context, "-fno-plt");
    // gcc_jit_context_add_command_line_option(context, "-flto");
    // gcc_jit_context_add_command_line_option(context, "-Ofast");

    // Create instruction block function
    pc_param =
        gcc_jit_context_new_param(context, NULL, parent->types.reg_type, "PC");
    function = gcc_jit_context_new_function(
        context, NULL, GCC_JIT_FUNCTION_EXPORTED, parent->types.void_type,
        name.c_str(), 1, &pc_param, 0);
    jump_block = gcc_jit_function_new_block(function, "jump_block");
  }

  inline constexpr auto pc_lval() -> gcc_jit_lvalue * {
    return parent->jit_pc_lval;
  }

  inline constexpr auto pc_rval() -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(parent->jit_pc_lval);
  }

  inline constexpr auto reg_lval(unsigned reg) -> gcc_jit_lvalue * {
    return parent->jit_reg_lvals[reg];
  }

  inline constexpr auto reg_rval(unsigned reg) -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(parent->jit_reg_lvals[reg]);
  }

  inline constexpr auto csr_lval(unsigned csr) -> gcc_jit_lvalue * {
    auto *index_rval = gcc_jit_context_new_rvalue_from_long(
        context, parent->types.reg_type, csr);
    return gcc_jit_context_new_array_access(context, NULL,
                                            parent->csrs_ptr_rval, index_rval);
  }

  inline constexpr auto csr_rval(unsigned csr) -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(csr_lval(csr));
  }

  inline constexpr auto cond_signed_reg_rval(unsigned reg, bool is_signed)
      -> gcc_jit_rvalue * {
    auto *rval = gcc_jit_lvalue_as_rvalue(parent->jit_reg_lvals[reg]);
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  inline constexpr auto to_64_t(gcc_jit_rvalue *rval, bool is_signed)
      -> gcc_jit_rvalue * {
    return is_signed ? gcc_jit_context_new_cast(context, NULL, rval,
                                                parent->types.i64_type)
                     : gcc_jit_context_new_cast(context, NULL, rval,
                                                parent->types.u64_type);
  }

  inline constexpr auto to_signed_reg_t_bitcast(gcc_jit_rvalue *rval)
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, NULL, rval,
                                       parent->types.signed_reg_type);
  }

  inline constexpr auto to_reg_t_bitcast(gcc_jit_rvalue *rval)
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, NULL, rval,
                                       parent->types.reg_type);
  }

  inline constexpr auto to_reg_t(gcc_jit_rvalue *rval) -> gcc_jit_rvalue * {
    return gcc_jit_context_new_cast(context, NULL, rval,
                                    parent->types.reg_type);
  }

  inline constexpr auto to_cond_signed_reg_t(gcc_jit_rvalue *rval,
                                             bool const is_signed)
      -> gcc_jit_rvalue * {
    return is_signed ? gcc_jit_context_new_cast(context, NULL, rval,
                                                parent->types.signed_reg_type)
                     : gcc_jit_context_new_cast(context, NULL, rval,
                                                parent->types.reg_type);
  }

  inline constexpr auto to_signed_reg_t(gcc_jit_rvalue *rval)
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_cast(context, NULL, rval,
                                    parent->types.signed_reg_type);
  }

  inline constexpr auto cond_signed_reg_t(bool const is_signed)
      -> gcc_jit_type * {
    return is_signed ? parent->types.signed_reg_type : parent->types.reg_type;
  }

  inline constexpr auto imm_rval(reg_t const imm, bool const is_signed)
      -> gcc_jit_rvalue * {
    auto *rval = gcc_jit_context_new_rvalue_from_long(
        context, parent->types.reg_type, imm);
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  auto compile(bool const jump_self) -> InstructionBlock {
    if (block_vector.empty()) {
      std::printf("[JIT] Error, compile() called with empty block_vector\n");
      std::exit(EXIT_FAILURE);
    }
    auto const start = std::chrono::steady_clock::now();

    gcc_jit_block *return_block = nullptr;
    if (has_branches) {
      return_block = gcc_jit_function_new_block(function, "branch_return");
      gcc_jit_block_end_with_void_return(return_block, NULL);
    }

    for (size_t i_blk = 0; i_blk + 1 < block_vector.size(); ++i_blk) {
      if (!block_vector[i_blk].branch_block) {
        // Non-branch blocks (except the last one) target the next block
        gcc_jit_block_end_with_jump(block_vector[i_blk].block, NULL,
                                    block_vector[i_blk + 1].block);
      } else {
        // Branch blocks target the next block and a return block. Whether we
        // return on taken or not taken depends on the first time the branch was
        // hit, as only the initial path is in the DBT block

        // Do this for now (slightly inefficient)
        // Result can be discarded, a branch that's not at the end guarantees
        // that either the taken or not taken path is in the same block
        (void)handle_branch_chaining(return_block, block_vector[i_blk]);

        // auto *jit_branch_taken_rval = gcc_jit_context_new_comparison(
        //     context, NULL, GCC_JIT_COMPARISON_EQ, pc_rval(),
        //     imm_rval(block_vector[i_blk].taken_target, false));
        // gcc_jit_block_end_with_conditional(
        //     block_vector[i_blk].block, NULL, jit_branch_taken_rval,
        //     block_vector[i_blk].initial_taken ? block_vector[i_blk + 1].block
        //                                       : return_block,
        //     block_vector[i_blk].initial_taken ? return_block
        //                                       : block_vector[i_blk +
        //                                       1].block);
      }
    }

    auto const last_block_info = block_vector.back();
    auto const end_branch = last_block_info.branch_block;
    if (end_branch) {
      auto const self_chain =
          handle_branch_chaining(return_block, block_vector.back());
      if (!self_chain) {
        // Self chaining happens in handle_branch_chaining()
        // No chain -> handle here
        gcc_jit_block_end_with_void_return(last_block_info.block, NULL);
      }
    } else if (jump_self) {
      // Last block unconditionally jumps/runs into itself
      for (size_t i = 0; i < block_vector.size(); ++i) {
        if (block_vector[i].target_pc == jump_target_pc) {
          gcc_jit_block_end_with_jump(block_vector.back().block, NULL,
                                      block_vector[i].block);
          break;
        }
      }
    } else {
      // Otherwise end with void return
      gcc_jit_block_end_with_void_return(block_vector.back().block, NULL);
    }

    // Jump block ends witch switch
    gcc_jit_block_end_with_switch(
        jump_block, NULL, gcc_jit_param_as_rvalue(pc_param),
        block_vector[0].block, case_vector.size(), case_vector.data());

    // TODO: currently leaking the result
    auto *block_result = gcc_jit_context_compile(context);
    gcc_jit_context_release(context);

    if (!block_result) {
      std::printf("JIT-Compilation Error!\n");
      std::exit(EXIT_FAILURE);
    }

    auto f = reinterpret_cast<BlockFunction>(
        gcc_jit_result_get_code(block_result, name.c_str()));

    auto const elapsed =
        std::chrono::duration<double>{std::chrono::steady_clock::now() - start}
            .count();
    return InstructionBlock{
        .is_compiled = true,
        .id = index,
        .comptime = elapsed,
        .f = f,
        .jit_result = block_result,
        .chain_info = ChainInfo{.end_branch = end_branch,
                                .end_pc_rel_jump = end_pc_rel_jump,
                                .has_chain = pending_has_chain,
                                .has_branch_chain = false,
                                .jump_target_pc = jump_target_pc,
                                .chain_id = pending_chain_id,
                                .branch_chain_id = 0},
    };
  }
};
#endif