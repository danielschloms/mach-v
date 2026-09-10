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

// Register + value printing

inline auto jit_print_write(JIT &jit, gcc_jit_block *block, unsigned const rd)
    -> void {
  if (rd != zero) {
    auto *format = gcc_jit_context_new_string_literal(
        jit.context, "Write x%u <- [ 0x%x | %u | %i ]\n");
    auto *rd_reg = jit.imm_rval(rd, false);
    auto *rd_uval = jit.reg_rval(rd);
    auto args = std::to_array({format, rd_reg, rd_uval, rd_uval, rd_uval});
    gcc_jit_block_add_eval(block, NULL,
                           gcc_jit_context_new_call(jit.context, NULL,
                                                    jit.parent->jit_printf,
                                                    args.size(), args.data()));
  }
}

inline auto jit_print_read_two(JIT &jit, gcc_jit_block *block,
                               unsigned const rs1, unsigned const rs2) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      jit.context, "Read x%u -> [ 0x%x | %u | %i ]\nRead "
                   "x%u -> [ 0x%x | %u | %i ]\n");
  auto *rs1_reg = jit.imm_rval(rs1, false);
  auto *rs2_reg = jit.imm_rval(rs2, false);
  auto *rs1_uval = jit.reg_rval(rs1);
  auto *rs2_uval = jit.reg_rval(rs2);
  auto args = std::to_array({format, rs1_reg, rs1_uval, rs1_uval, rs1_uval,
                             rs2_reg, rs2_uval, rs2_uval, rs2_uval});
  gcc_jit_block_add_eval(block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit.parent->jit_printf,
                                                  args.size(), args.data()));
}

inline auto jit_print_read_one(JIT &jit, gcc_jit_block *block,
                               unsigned const reg) -> void {
  if (reg != zero) {
    auto *format = gcc_jit_context_new_string_literal(
        jit.context, "Read x%u -> [ 0x%x | %u | %i ]\n");
    auto *rs1_reg = jit.imm_rval(reg, false);
    auto *rs1_uval = jit.reg_rval(reg);
    auto args = std::to_array({format, rs1_reg, rs1_uval, rs1_uval, rs1_uval});
    gcc_jit_block_add_eval(block, NULL,
                           gcc_jit_context_new_call(jit.context, NULL,
                                                    jit.parent->jit_printf,
                                                    args.size(), args.data()));
  }
}

inline auto jit_print_read_mem(JIT &jit, gcc_jit_block *block,
                               gcc_jit_rvalue *mem_val,
                               gcc_jit_rvalue *mem_addr) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      jit.context, "Read M[0x%x] -> [ 0x%x | %u | %i ]\n");
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit.parent->jit_printf,
                                                  args.size(), args.data()));
}

inline auto jit_print_write_mem(JIT &jit, gcc_jit_block *block,
                                gcc_jit_rvalue *mem_val,
                                gcc_jit_rvalue *mem_addr) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      jit.context, "Write M[0x%x] <- [ 0x%x | %u | %i ]\n");
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit.parent->jit_printf,
                                                  args.size(), args.data()));
}