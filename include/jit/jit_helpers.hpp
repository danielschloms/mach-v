/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides common JIT compilation functionality
 * required for all instructions.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstddef>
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

  // Create a new block
  return gcc_jit_function_new_block(jit.function, name);
}

inline constexpr auto postlude(JIT &jit, CPU &cpu, gcc_jit_block *block)
    -> void {

  // This needs to be a constant value, so the rval needs to be created like
  // this
  auto *pc_rval = jit.imm_rval(cpu.pc, false);

#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {gcc_jit_context_new_string_literal(
      jit.context, (cpu.asm_string + "\n").c_str())};
  gcc_jit_block_add_eval(
      block, NULL,
      gcc_jit_context_new_call(jit.context, NULL,
                               jit.parent->functions.jit_printf, 1, args));
#endif

  // Increment instruction count
  gcc_jit_block_add_assignment_op(
      block, NULL, jit.parent->jit_instruction_count_lval,
      GCC_JIT_BINARY_OP_PLUS, jit.parent->jit_const_1_rval);

  // Add PC to target map
  cpu.pc_target_map[cpu.pc] = jit.index;

  // Push to vector of blocks/cases
  jit.block_vector.push_back(BlockInfo{.target_pc = cpu.pc,
                                       .block = block,
                                       .branch_block = false,
                                       .initial_taken = false});
  jit.case_vector.push_back(
      gcc_jit_context_new_case(jit.context, pc_rval, pc_rval, block));
}

inline constexpr auto postlude_branch(JIT &jit, CPU &cpu, gcc_jit_block *block,
                                      bool initial_taken, reg_t pc_taken,
                                      reg_t pc_not_taken) -> void {

  jit.has_branches = true;

  // This needs to be a constant value, so the rval needs to be created like
  // this
  auto *pc_rval = jit.imm_rval(cpu.pc, false);

#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {gcc_jit_context_new_string_literal(
      jit.context, (cpu.asm_string + "\n").c_str())};
  gcc_jit_block_add_eval(
      block, NULL,
      gcc_jit_context_new_call(jit.context, NULL,
                               jit.parent->functions.jit_printf, 1, args));
#endif

  // Increment instruction count
  gcc_jit_block_add_assignment_op(
      block, NULL, jit.parent->jit_instruction_count_lval,
      GCC_JIT_BINARY_OP_PLUS, jit.parent->jit_const_1_rval);

  // Add PC to target map
  cpu.pc_target_map[cpu.pc] = jit.index;

  // Push to vector of blocks/cases
  jit.block_vector.push_back(BlockInfo{.target_pc = cpu.pc,
                                       .block = block,
                                       .branch_block = true,
                                       .initial_taken = initial_taken,
                                       .taken_target = pc_taken,
                                       .not_taken_target = pc_not_taken});
  jit.case_vector.push_back(
      gcc_jit_context_new_case(jit.context, pc_rval, pc_rval, block));
}

inline auto jit_increment_pc(JIT &jit, gcc_jit_block *block,
                             reg_t const increment) -> void {

  // Result is new PC
  auto *new_pc_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->types.reg_type,
      jit.pc_rval(), jit.imm_rval(increment, false));

  gcc_jit_block_add_assignment(block, NULL, jit.parent->jit_pc_lval,
                               new_pc_rval);
}

// Register + value printing

inline auto jit_print_write(JIT &jit, gcc_jit_block *block, unsigned const rd)
    -> void {
  if (rd != zero) {
    auto *format = gcc_jit_context_new_string_literal(
        jit.context, "Write %s <- [ 0x%x | %u | %i ]\n");
    // auto *rd_reg = jit.imm_rval(rd, false);
    auto *rd_reg =
        gcc_jit_context_new_string_literal(jit.context, abi_name_table[rd]);
    auto *rd_uval = jit.reg_rval(rd);
    auto args = std::to_array({format, rd_reg, rd_uval, rd_uval, rd_uval});
    gcc_jit_block_add_eval(
        block, NULL,
        gcc_jit_context_new_call(jit.context, NULL,
                                 jit.parent->functions.jit_printf, args.size(),
                                 args.data()));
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
  gcc_jit_block_add_eval(
      block, NULL,
      gcc_jit_context_new_call(jit.context, NULL,
                               jit.parent->functions.jit_printf, args.size(),
                               args.data()));
}

inline auto jit_print_read_one(JIT &jit, gcc_jit_block *block,
                               unsigned const reg) -> void {
  if (reg != zero) {
    auto *format = gcc_jit_context_new_string_literal(
        jit.context, "Read %s -> [ 0x%x | %u | %i ]\n");
    // auto *rs1_reg = jit.imm_rval(reg, false);
    auto *rs1_reg =
        gcc_jit_context_new_string_literal(jit.context, abi_name_table[reg]);
    auto *rs1_uval = jit.reg_rval(reg);
    auto args = std::to_array({format, rs1_reg, rs1_uval, rs1_uval, rs1_uval});
    gcc_jit_block_add_eval(
        block, NULL,
        gcc_jit_context_new_call(jit.context, NULL,
                                 jit.parent->functions.jit_printf, args.size(),
                                 args.data()));
  }
}

inline auto jit_print_read_mem(JIT &jit, gcc_jit_block *block,
                               gcc_jit_rvalue *mem_val,
                               gcc_jit_rvalue *mem_addr) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      jit.context, "Read M[0x%x] -> [ 0x%x | %u | %i ]\n");
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(
      block, NULL,
      gcc_jit_context_new_call(jit.context, NULL,
                               jit.parent->functions.jit_printf, args.size(),
                               args.data()));
}

inline auto jit_print_write_mem(JIT &jit, gcc_jit_block *block,
                                gcc_jit_rvalue *mem_val,
                                gcc_jit_rvalue *mem_addr) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      jit.context, "Write M[0x%x] <- [ 0x%x | %u | %i ]\n");
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(
      block, NULL,
      gcc_jit_context_new_call(jit.context, NULL,
                               jit.parent->functions.jit_printf, args.size(),
                               args.data()));
}

inline auto jit_print_dash(JIT &jit, gcc_jit_block *block) -> void {

  auto *format =
      gcc_jit_context_new_string_literal(jit.context, "==========\n");
  auto args = std::to_array({format});
  gcc_jit_block_add_eval(
      block, NULL,
      gcc_jit_context_new_call(jit.context, NULL,
                               jit.parent->functions.jit_printf, args.size(),
                               args.data()));
}