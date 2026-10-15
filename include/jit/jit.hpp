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
#include <cstdint>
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
  size_t id = 0;
  double comptime = 0.0;
  BlockFunction f;
  gcc_jit_result *jit_result;
  ChainInfo chain_info = ChainInfo{};
  // Whether the block has been compiled yet. Blocks are compiled lazily, when
  // they are first re-entered, so that cold blocks are never compiled.
  bool is_compiled = false;
};

struct PrevBlockInfo {
  bool active_prev_block = false;
  size_t prev_block_id = 0;
};

static constexpr auto block_vector_reserve = 20;

struct BlockInfo {
  reg_t target_pc = 0;
  gcc_jit_block *block = nullptr;
};

#ifdef INTERPRETED
struct JITParent {
  JITParent([[maybe_unused]] CPU &cpu) {}
};

struct JIT {
  JIT([[maybe_unused]] size_t const index, [[maybe_unused]] JITParent *parent) {
  }
};
#else
struct JITParent {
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

  // Parent context & result
  gcc_jit_context *context = nullptr;
  gcc_jit_result *result = nullptr;

  // Imported functions
  gcc_jit_function *jit_printf = nullptr;
  gcc_jit_function *jit_mmu_read_to_reg = nullptr;
  gcc_jit_function *jit_mmu_write = nullptr;

  // CPU lvals & rvals
  gcc_jit_lvalue *jit_pc_lval = nullptr;
  gcc_jit_lvalue *jit_instruction_count_lval = nullptr;
  std::array<gcc_jit_lvalue *, n_registers> jit_reg_lvals{nullptr};
  gcc_jit_rvalue *jit_mem_base_ptr_rval = nullptr;
  gcc_jit_rvalue *jit_mem_base_reg_t_rval = nullptr;
  gcc_jit_rvalue *csrs_ptr_rval = nullptr;

  // Common constants
  gcc_jit_rvalue *jit_const_1_rval = nullptr;

  JITParent() = delete;
  JITParent(CPU &cpu) {
    // Create new parent context
    context = gcc_jit_context_acquire();

    // Set O3 optimization level
    gcc_jit_context_set_int_option(context,
                                   GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL, 3);

    // Set -march=native, -mtune=native
    gcc_jit_context_add_driver_option(context, "-march=native");
    gcc_jit_context_add_driver_option(context, "-mtune=native");
    // gcc_jit_context_add_driver_option(context, "-Ofast");

    // Create necessary types
    void_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID);
    bool_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_BOOL);
    u8_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT8_T);
    u16_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UNSIGNED_SHORT);
    u32_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT32_T);
    u64_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT64_T);
    i64_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT64_T);
    uintptr_type =
        gcc_jit_context_get_int_type(context, sizeof(uintptr_t), false);
    const_char_ptr_type =
        gcc_jit_context_get_type(context, GCC_JIT_TYPE_CONST_CHAR_PTR);
    reg_type = gcc_jit_context_get_type(context, JIT_REG_TYPE);
    signed_reg_type = gcc_jit_context_get_type(context, JIT_SIGNED_REG_TYPE);

    // Pointer types
    reg_ptr_type = gcc_jit_type_get_pointer(reg_type);
    void_ptr_type = gcc_jit_type_get_pointer(void_type);
    u8_ptr_type = gcc_jit_type_get_pointer(u8_type);
    u16_ptr_type = gcc_jit_type_get_pointer(u16_type);
    u32_ptr_type = gcc_jit_type_get_pointer(u32_type);
    u64_ptr_type = gcc_jit_type_get_pointer(u64_type);

    // Common CPU lvals & rvals
    // PC
    auto *const jit_pc_ptr =
        gcc_jit_context_new_rvalue_from_ptr(context, reg_ptr_type, &cpu.pc);
    jit_pc_lval = gcc_jit_rvalue_dereference(jit_pc_ptr, NULL);

    // Memory address
    jit_mem_base_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
        context, u8_ptr_type, MMU::get_memory_pointer());
    // gcc_jit_context_new_rvalue_from_ptr(context, u8_ptr_type, cpu.memory);
    // TODO: this should probably be uintptr_type
    jit_mem_base_reg_t_rval = gcc_jit_context_new_bitcast(
        context, NULL, jit_mem_base_ptr_rval, u64_type);

    // Registers
    auto *const jit_register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
        context, reg_ptr_type, cpu.registers.data());
    for (size_t i = 0; i < jit_reg_lvals.size(); ++i) {
      auto *const index_rval =
          gcc_jit_context_new_rvalue_from_long(context, reg_type, i);
      jit_reg_lvals[i] = gcc_jit_context_new_array_access(
          context, NULL, jit_register_ptr_rval, index_rval);
    }

    // CSRs
    csrs_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(context, reg_ptr_type,
                                                        cpu.csrs.data());

    // Instruction counter
    auto *jit_instruction_count_ptr = gcc_jit_context_new_rvalue_from_ptr(
        context, u64_ptr_type, &cpu.instruction_count);
    jit_instruction_count_lval =
        gcc_jit_rvalue_dereference(jit_instruction_count_ptr, NULL);

    // Constants
    jit_const_1_rval =
        gcc_jit_context_new_rvalue_from_long(context, u64_type, 1U);

    // Printf
    gcc_jit_param *param_format =
        gcc_jit_context_new_param(context, NULL, const_char_ptr_type, "format");
    jit_printf = gcc_jit_context_new_function(
        context, NULL, GCC_JIT_FUNCTION_IMPORTED,
        gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT), "printf", 1,
        &param_format, 1);

    // MMU read to register
    gcc_jit_param *param_read_to_reg_address =
        gcc_jit_context_new_param(context, NULL, reg_type, "read_address");
    gcc_jit_param *param_read_to_reg_dest_ptr =
        gcc_jit_context_new_param(context, NULL, void_ptr_type, "dest");
    gcc_jit_param *param_read_to_reg_n_bytes =
        gcc_jit_context_new_param(context, NULL, u32_type, "read_n_bytes");
    gcc_jit_param *param_read_to_reg_is_signed =
        gcc_jit_context_new_param(context, NULL, bool_type, "is_signed");
    auto params_mmu_read_to_reg =
        std::to_array({param_read_to_reg_address, param_read_to_reg_dest_ptr,
                       param_read_to_reg_n_bytes, param_read_to_reg_is_signed});
    jit_mmu_read_to_reg = gcc_jit_context_new_function(
        context, NULL, GCC_JIT_FUNCTION_IMPORTED, bool_type, "mmu_read_to_reg",
        params_mmu_read_to_reg.size(), params_mmu_read_to_reg.data(), false);

    // MMU write
    gcc_jit_param *param_write_address =
        gcc_jit_context_new_param(context, NULL, reg_type, "write_address");
    gcc_jit_param *param_src_ptr =
        gcc_jit_context_new_param(context, NULL, void_ptr_type, "src");
    gcc_jit_param *param_write_n_bytes =
        gcc_jit_context_new_param(context, NULL, u32_type, "write_n_bytes");
    auto params_mmu_write = std::to_array(
        {param_write_address, param_src_ptr, param_write_n_bytes});
    jit_mmu_write = gcc_jit_context_new_function(
        context, NULL, GCC_JIT_FUNCTION_IMPORTED, bool_type, "mmu_write", 3,
        params_mmu_write.data(), false);

    // Compile, so children can use it
    result = gcc_jit_context_compile(context);
  }
};

struct JIT {

  bool initialized = false;
  bool done = false;
  bool end_branch = false;
  bool end_pc_rel_jump = false;

  JITParent *parent;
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

  JIT(size_t const index, JITParent *parent)
      : parent(parent), name(std::string("bf_") + std::to_string(index)),
        index(index) {

    block_vector.reserve(block_vector_reserve);
    case_vector.reserve(block_vector_reserve);
    context = gcc_jit_context_new_child_context(parent->context);

    // Set O3 optimization level
    gcc_jit_context_set_int_option(context,
                                   GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL, 3);

    // Create instruction block function
    pc_param = gcc_jit_context_new_param(context, NULL, parent->reg_type, "PC");
    function = gcc_jit_context_new_function(
        context, NULL, GCC_JIT_FUNCTION_EXPORTED, parent->void_type,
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
    auto *index_rval =
        gcc_jit_context_new_rvalue_from_long(context, parent->reg_type, csr);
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
    return is_signed
               ? gcc_jit_context_new_cast(context, NULL, rval, parent->i64_type)
               : gcc_jit_context_new_cast(context, NULL, rval,
                                          parent->u64_type);
  }

  inline constexpr auto to_signed_reg_t_bitcast(gcc_jit_rvalue *rval)
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, NULL, rval,
                                       parent->signed_reg_type);
  }

  inline constexpr auto to_reg_t_bitcast(gcc_jit_rvalue *rval)
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, NULL, rval, parent->reg_type);
  }

  inline constexpr auto to_reg_t(gcc_jit_rvalue *rval) -> gcc_jit_rvalue * {
    return gcc_jit_context_new_cast(context, NULL, rval, parent->reg_type);
  }

  inline constexpr auto to_cond_signed_reg_t(gcc_jit_rvalue *rval,
                                             bool const is_signed)
      -> gcc_jit_rvalue * {
    return is_signed ? gcc_jit_context_new_cast(context, NULL, rval,
                                                parent->signed_reg_type)
                     : gcc_jit_context_new_cast(context, NULL, rval,
                                                parent->reg_type);
  }

  inline constexpr auto to_signed_reg_t(gcc_jit_rvalue *rval)
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_cast(context, NULL, rval,
                                    parent->signed_reg_type);
  }

  inline constexpr auto cond_signed_reg_t(bool const is_signed)
      -> gcc_jit_type * {
    return is_signed ? parent->signed_reg_type : parent->reg_type;
  }

  inline constexpr auto imm_rval(reg_t const imm, bool const is_signed)
      -> gcc_jit_rvalue * {
    auto *rval =
        gcc_jit_context_new_rvalue_from_long(context, parent->reg_type, imm);
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  auto compile() -> InstructionBlock {
    if (block_vector.empty()) {
      std::printf("JIT Error: compile() called with empty block_vector!\n");
      std::exit(EXIT_FAILURE);
    }
    auto const start = std::chrono::steady_clock::now();
    // JIT.done is set if conditional branch / JALR was hit
    // Then we compile the context
    for (size_t i_blk = 0; i_blk + 1 < block_vector.size(); ++i_blk) {
      // Each block (except the last one) targets the next block
      gcc_jit_block_end_with_jump(block_vector[i_blk].block, NULL,
                                  block_vector[i_blk + 1].block);
    }

    auto const jump_self =
        jump_target_pc >= first_pc && jump_target_pc <= last_pc;

    if (end_branch && jump_self) {
      // Last block has a branch into itself, end block with conditional.
      // Either go to target block, or go to dummy return block.
      auto *jit_dummy_return =
          gcc_jit_function_new_block(function, "dummy_return");
      gcc_jit_block_end_with_void_return(jit_dummy_return, NULL);
      auto *jit_branch_taken_rval = gcc_jit_context_new_comparison(
          context, NULL, GCC_JIT_COMPARISON_EQ, pc_rval(),
          imm_rval(jump_target_pc, false));
      for (size_t i = 0; i < block_vector.size(); ++i) {
        // TODO: can this be more efficient?
        if (block_vector[i].target_pc == jump_target_pc) {
          gcc_jit_block_end_with_conditional(
              block_vector[block_vector.size() - 1].block, NULL,
              jit_branch_taken_rval, block_vector[i].block, jit_dummy_return);
          break;
        }
      }
    } else if (end_pc_rel_jump && jump_self) {
      // Last block unconditionally jumps to itself.
      for (size_t i = 0; i < block_vector.size(); ++i) {
        if (block_vector[i].target_pc == jump_target_pc) {
          gcc_jit_block_end_with_jump(
              block_vector[block_vector.size() - 1].block, NULL,
              block_vector[i].block);
          break;
        }
      }
    } else {
      // Otherwise end with void return
      gcc_jit_block_end_with_void_return(
          block_vector[block_vector.size() - 1].block, NULL);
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
        .id = index,
        .comptime = elapsed,
        .f = f,
        .jit_result = block_result,
        .chain_info = ChainInfo{.end_branch = end_branch,
                                .end_pc_rel_jump = end_pc_rel_jump,
                                .has_chain = false,
                                .has_branch_chain = false,
                                .jump_target_pc = jump_target_pc,
                                .chain_id = 0,
                                .branch_chain_id = 0},
    };
  }
};
#endif