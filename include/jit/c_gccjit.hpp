#pragma once

#include <architecture/architecture.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <decoder/riscv.hpp>
#include <libgccjit.h>
#include <string>
#include <vector>

using BlockFunction = void (*)(uint64_t);

static constexpr auto block_vector_reserve = 20;

struct BlockInfo {
  reg_t target_pc = 0;
  gcc_jit_block *block = nullptr;
};

struct JITParent {
  gcc_jit_type *void_type = nullptr;
  gcc_jit_type *u8_type = nullptr;
  gcc_jit_type *u16_type = nullptr;
  gcc_jit_type *i32_type = nullptr;
  gcc_jit_type *u32_type = nullptr;
  gcc_jit_type *u64_type = nullptr;

  gcc_jit_type *const_char_ptr_type = nullptr;
  gcc_jit_type *reg_type = nullptr;
  gcc_jit_type *signed_reg_type = nullptr;

  gcc_jit_type *reg_ptr_type = nullptr;
  gcc_jit_type *u8_ptr_type = nullptr;
  gcc_jit_type *u16_ptr_type = nullptr;
  gcc_jit_type *u32_ptr_type = nullptr;
  gcc_jit_type *u64_ptr_type = nullptr;

  gcc_jit_context *context = nullptr;
  gcc_jit_function *jit_printf = nullptr;
  gcc_jit_result *result = nullptr;

  gcc_jit_lvalue *jit_pc_lval = nullptr;
  gcc_jit_lvalue *jit_instruction_count_lval = nullptr;
  std::array<gcc_jit_lvalue *, 32> jit_reg_lvals{nullptr};
  gcc_jit_rvalue *jit_const_1_rval = nullptr;
  gcc_jit_rvalue *jit_const_2_rval = nullptr;
  gcc_jit_rvalue *jit_const_4_rval = nullptr;

  JITParent() = delete;
  JITParent(CPU &cpu) {
    // Create new parent context
    context = gcc_jit_context_acquire();

    // Set O3 optimization level
    gcc_jit_context_set_int_option(context,
                                   GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL, 3);

    // Set -march=native, -mtune=native
    // gcc_jit_context_add_driver_option(context, "-march=native");
    // gcc_jit_context_add_driver_option(context, "-mtune=native");
    // gcc_jit_context_add_driver_option(context, "-Ofast");

    // Create necessary types
    void_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID);
    u8_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT8_T);
    u16_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UNSIGNED_SHORT);
    i32_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT32_T);
    u32_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT32_T);
    u64_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT64_T);
    const_char_ptr_type =
        gcc_jit_context_get_type(context, GCC_JIT_TYPE_CONST_CHAR_PTR);
    reg_type = gcc_jit_context_get_type(context, JIT_REG_TYPE);
    signed_reg_type = gcc_jit_context_get_type(context, JIT_SIGNED_REG_TYPE);

    // Pointer types
    reg_ptr_type = gcc_jit_type_get_pointer(reg_type);
    u8_ptr_type = gcc_jit_type_get_pointer(u8_type);
    u16_ptr_type = gcc_jit_type_get_pointer(u16_type);
    u32_ptr_type = gcc_jit_type_get_pointer(u32_type);
    u64_ptr_type = gcc_jit_type_get_pointer(u64_type);

    // Common CPU lvals & rvals
    // PC
    auto *jit_pc_ptr =
        gcc_jit_context_new_rvalue_from_ptr(context, reg_ptr_type, &cpu.pc);
    jit_pc_lval = gcc_jit_rvalue_dereference(jit_pc_ptr, NULL);

    // Registers
    auto *jit_register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
        context, reg_ptr_type, cpu.registers.data());
    for (unsigned i = 0; i < jit_reg_lvals.size(); ++i) {
      auto *index_rval =
          gcc_jit_context_new_rvalue_from_int(context, u32_type, i);
      jit_reg_lvals[i] = gcc_jit_context_new_array_access(
          context, NULL, jit_register_ptr_rval, index_rval);
    }

    // Instruction counter
    auto *jit_instruction_count_ptr = gcc_jit_context_new_rvalue_from_ptr(
        context, u64_ptr_type, &cpu.instruction_count);
    jit_instruction_count_lval =
        gcc_jit_rvalue_dereference(jit_instruction_count_ptr, NULL);

    // Constants
    jit_const_1_rval =
        gcc_jit_context_new_rvalue_from_long(context, u64_type, 1U);
    jit_const_2_rval =
        gcc_jit_context_new_rvalue_from_long(context, reg_type, 2U);
    jit_const_4_rval =
        gcc_jit_context_new_rvalue_from_long(context, reg_type, 4U);

    // Printf
    gcc_jit_param *param_format =
        gcc_jit_context_new_param(context, NULL, const_char_ptr_type, "format");
    jit_printf = gcc_jit_context_new_function(
        context, NULL, GCC_JIT_FUNCTION_IMPORTED,
        gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT), "printf", 1,
        &param_format, 1);

    // Compile, so children can use it
    result = gcc_jit_context_compile(context);
  }
};

struct C_GCCJIT {

  JITParent *parent = nullptr;

  // TODO: currently leaking context and result pointers!
  C_GCCJIT() = delete;
  C_GCCJIT(C_GCCJIT &x) = delete;
  C_GCCJIT(size_t index, JITParent *parent)
      : parent(parent), name(std::string("bf_") + std::to_string(index)) {

    block_vector.reserve(block_vector_reserve);
    case_vector.reserve(block_vector_reserve);
    context = gcc_jit_context_new_child_context(parent->context);

    // Create instruction block function
    pc_param = gcc_jit_context_new_param(context, NULL, parent->u64_type, "PC");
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

  inline constexpr auto cond_signed_reg_rval(unsigned reg, bool is_signed)
      -> gcc_jit_rvalue * {
    auto *rval = gcc_jit_lvalue_as_rvalue(parent->jit_reg_lvals[reg]);
    return is_signed ? to_signed(rval) : rval;
  }

  inline constexpr auto to_signed(gcc_jit_rvalue *rval) -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, NULL, rval,
                                       parent->signed_reg_type);
  }

  inline constexpr auto to_unsigned(gcc_jit_rvalue *rval) -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, NULL, rval, parent->reg_type);
  }

  inline constexpr auto cond_signed_from_imm(reg_t const imm,
                                             bool const is_signed)
      -> gcc_jit_rvalue * {
    auto *rval =
        gcc_jit_context_new_rvalue_from_long(context, parent->reg_type, imm);
    return is_signed ? to_signed(rval) : rval;
  }

  auto compile() -> BlockFunction {
    // JIT.done is set if conditional branch / JALR was hit
    // Then we compile the context
    for (size_t i_blk = 0; i_blk < block_vector.size() - 1; ++i_blk) {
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
      auto *jit_pc_rval = gcc_jit_lvalue_as_rvalue(parent->jit_pc_lval);
      auto *jit_branch_target_pc_rval = gcc_jit_context_new_rvalue_from_long(
          context, parent->reg_type, jump_target_pc);
      auto *jit_branch_taken_rval = gcc_jit_context_new_comparison(
          context, NULL, GCC_JIT_COMPARISON_EQ, jit_pc_rval,
          jit_branch_target_pc_rval);
      for (size_t i = 0; i < block_vector.size(); ++i) {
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

    auto block_result = gcc_jit_context_compile(context);

    if (!block_result) {
      std::printf("JIT-Compilation Error!\n");
      std::exit(EXIT_FAILURE);
    }

    auto f = reinterpret_cast<BlockFunction>(
        gcc_jit_result_get_code(block_result, name.c_str()));

    return f;
  }

  bool initialized = false;
  bool done = false;
  bool end_branch = false;
  bool end_pc_rel_jump = false;
  std::string name;

  reg_t first_pc = 0;
  reg_t last_pc = 0;
  reg_t jump_target_pc = 0;
  uint64_t n_instructions = 0;

  gcc_jit_param *pc_param = nullptr;
  gcc_jit_context *context = nullptr;
  gcc_jit_function *function = nullptr;
  gcc_jit_block *jump_block = nullptr;

  std::vector<BlockInfo> block_vector{};
  std::vector<gcc_jit_case *> case_vector{};

  std::vector<std::string> asm_strings;
};

auto jit_nop(C_GCCJIT &jit, CPU &cpu, reg_t const pc_increment) -> void;

auto jit_binary_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                   uint32_t const rs2, uint32_t const rd,
                   gcc_jit_binary_op const op, bool const arith_shift,
                   reg_t const pc_increment) -> void;

auto jit_imm_binary_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const imm, uint32_t const rd,
                       gcc_jit_binary_op const op, bool const arith_shift,
                       reg_t const pc_increment) -> void;

auto jit_binary_cmp_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const rs2, uint32_t const rd,
                       gcc_jit_comparison const cmp_op, bool const is_signed,
                       reg_t const pc_increment) -> void;

auto jit_imm_binary_cmp_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                           uint32_t const imm, uint32_t const rd,
                           gcc_jit_comparison const cmp_op,
                           bool const is_signed, reg_t const pc_increment)
    -> void;

auto jit_static_assignment(C_GCCJIT &jit, CPU &cpu, uint32_t const rd,
                           uint32_t const value, reg_t const pc_increment)
    -> void;

auto jit_load(C_GCCJIT &jit, CPU &cpu, uint32_t const rd,
              uint32_t const address, size_t const n_bytes,
              reg_t const pc_increment) -> void;

auto jit_store(C_GCCJIT &jit, CPU &cpu, uint32_t const rs2,
               uint32_t const address, size_t const n_bytes,
               reg_t const pc_increment) -> void;

auto jit_branch_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                   uint32_t const rs2, reg_t taken_offset,
                   reg_t not_taken_offset, gcc_jit_comparison const cmp_op,
                   bool const signed_op) -> void;

auto jit_jal_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rd, reg_t const simm,
                reg_t const pc_increment) -> void;

auto jit_jalr_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rd, uint32_t const rs1,
                 reg_t const simm, reg_t const pc_increment) -> void;