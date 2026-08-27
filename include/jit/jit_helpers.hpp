/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides common JIT compilation functionality
 * required for all instructions.
 */

#pragma once

#include <architecture/architecture.hpp>
#include <cstddef>
#include <decoder/riscv.hpp>
#include <jit/jit.hpp>
#include <libgccjit.h>

// --- Public function definitions ---

inline constexpr auto prelude(JIT &jit, reg_t pc, char const *name)
    -> gcc_jit_block * {
  // If this is the first instruction of the C_GCCJIT context, initialize it and
  // set first PC to this PC
  jit.first_pc |= (!jit.initialized) * pc;
  jit.initialized = true;

  // Update last pc
  jit.last_pc = pc;
  jit.n_instructions++;

  // Create a new block
  return gcc_jit_function_new_block(jit.function, name);
}

inline constexpr auto postlude(JIT &jit, CPU &cpu, gcc_jit_block *block)
    -> void {

  auto *pc_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->u64_type, cpu.pc);

#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {
      gcc_jit_context_new_string_literal(jit.context, cpu.asm_string.c_str())};
  gcc_jit_block_add_eval(block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit.parent->jit_printf, 1,
                                                  args));
#endif

  // Increment instruction count
  gcc_jit_block_add_assignment_op(
      block, NULL, jit.parent->jit_instruction_count_lval,
      GCC_JIT_BINARY_OP_PLUS, jit.parent->jit_const_1_rval);

  // Push to vector of blocks/cases
  jit.block_vector.push_back(BlockInfo{.target_pc = cpu.pc, .block = block});
  jit.case_vector.push_back(
      gcc_jit_context_new_case(jit.context, pc_rval, pc_rval, block));
}

inline auto jit_increment_pc(JIT &jit, gcc_jit_block *block,
                             reg_t const increment) -> void {
  auto *jit_pc_rval = gcc_jit_lvalue_as_rvalue(jit.parent->jit_pc_lval);

  // Get increment rval
  auto *jit_increment_rval = jit.parent->jit_const_4_rval;
  if (increment == 2) {
    jit_increment_rval = jit.parent->jit_const_2_rval;
  } else if (increment != 4) {
    jit_increment_rval = gcc_jit_context_new_rvalue_from_long(
        jit.context, jit.parent->reg_type, increment);
  }

  // Result is new PC
  auto *new_pc_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->reg_type,
      jit_pc_rval, jit_increment_rval);

  gcc_jit_block_add_assignment(block, NULL, jit.parent->jit_pc_lval,
                               new_pc_rval);
}