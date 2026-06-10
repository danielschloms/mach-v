#pragma once

#include <architecture/architecture.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <decoder/riscv.hpp>
#include <libgccjit.h>
#include <string>
#include <vector>

using BlockFunction = void (*)(uint64_t);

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

  JITParent() {
    // Create new parent context
    context = gcc_jit_context_acquire();

    // Set O3 optimization level
    gcc_jit_context_set_int_option(context,
                                   GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL, 3);

#ifdef NATIVE
    // Set -march=native, -mtune=native
    gcc_jit_context_add_driver_option(context, "-march=native");
    gcc_jit_context_add_driver_option(context, "-mtune=native");
    // gcc_jit_context_add_driver_option(jit_context, "-Ofast");
#endif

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

    context = gcc_jit_context_new_child_context(parent->context);

    // Create instruction block function
    pc_param = gcc_jit_context_new_param(context, NULL, parent->u64_type, "PC");
    function = gcc_jit_context_new_function(
        context, NULL, GCC_JIT_FUNCTION_EXPORTED, parent->void_type,
        name.c_str(), 1, &pc_param, 0);
    jump_block = gcc_jit_function_new_block(function, "jump_block");
  }

  auto compile() -> BlockFunction {
    // JIT.done is set if conditional branch / JALR was hit
    // Then we compile the context
    for (size_t i_blk = 0; i_blk < block_vector.size() - 1; ++i_blk) {
      // Each block (except the last one) targets the next block
      gcc_jit_block_end_with_jump(block_vector[i_blk], NULL,
                                  block_vector[i_blk + 1]);
    }

    // Last block ends with void return
    gcc_jit_block_end_with_void_return(block_vector[block_vector.size() - 1],
                                       NULL);

    // Jump block ends witch switch
    gcc_jit_block_end_with_switch(
        jump_block, NULL, gcc_jit_param_as_rvalue(pc_param), block_vector[0],
        case_vector.size(), case_vector.data());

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
  bool can_branch = false;
  std::string name;

  reg_t first_pc = 0;
  reg_t last_pc = 0;
  reg_t branch_target_pc = 0;
  uint64_t n_instructions = 0;

  gcc_jit_param *pc_param = nullptr;
  gcc_jit_context *context = nullptr;
  gcc_jit_function *function = nullptr;
  gcc_jit_block *jump_block = nullptr;

  std::vector<gcc_jit_block *> block_vector{};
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
                           bool const is_signed,
                           reg_t const pc_increment) -> void;

auto jit_static_assignment(C_GCCJIT &jit, CPU &cpu, uint32_t const rd,
                           uint32_t const value,
                           reg_t const pc_increment) -> void;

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

auto jit_jalr_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rd, uint32_t const rs1,
                 reg_t const simm, reg_t const pc_increment) -> void;