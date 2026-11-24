/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides common JIT compilation functionality
 * required for all instructions.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>

namespace gccjit {

// --- Private function definitions ---

auto GCCJIT::tb_end_block(gcc_jit_block *block) -> void {
  for (size_t i = 0; i < 32; ++i) {
    if (!dirty[i]) {
      continue;
    }
    gcc_jit_block_add_assignment(block, nullptr, parent->reg_lvals[i],
                                 greg_rval(i));
  }
  gcc_jit_block_add_assignment_op(block, nullptr, parent->icount_lval,
                                  GCC_JIT_BINARY_OP_PLUS,
                                  gcc_jit_lvalue_as_rvalue(icount));
}

auto GCCJIT::get_return_block() -> gcc_jit_block * {
  if (return_block == nullptr) {
    return_block = gcc_jit_function_new_block(function, "return");
    tb_end_block(return_block);
    gcc_jit_block_end_with_void_return(return_block, nullptr);
  }
  return return_block;
}

// --- Public function definitions ---

auto GCCJIT::prelude(char const *name) -> gcc_jit_block * {
  initialized = true;

  // Create a new block
  return gcc_jit_function_new_block(function, name);
}

auto GCCJIT::postlude_rel(CPU &cpu, gcc_jit_block *block,
                          reg_t const pc_increment) -> void {

  // Save next PC
  last_rel = true;
  last_rel_next_pc = cpu.pc + pc_increment;

  // This needs to be a constant value, so the rval needs to be created like
  // this
  auto *pc_rval = imm_rval(cpu.pc, false);

#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {gcc_jit_context_new_string_literal(
      context, (cpu.asm_string + "\n").c_str())};
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  1, args));
#endif

  // Increment instruction count
  gcc_jit_block_add_assignment_op(block, nullptr, icount,
                                  GCC_JIT_BINARY_OP_PLUS, parent->const_1_rval);

  // Add PC to target map
  cpu.pc_target_map[cpu.pc] = index;

  // Push to vector of blocks/cases
  block_vector.push_back(BlockInfo{
      .target_pc = cpu.pc,
      .block = block,
      .branch_block = false,
      .initial_taken = false,
  });
  case_vector.push_back(
      gcc_jit_context_new_case(context, pc_rval, pc_rval, block));
}

auto GCCJIT::postlude_abs(CPU &cpu, gcc_jit_block *block) -> void {

  last_rel = false;

  // This needs to be a constant value, so the rval needs to be created like
  // this
  auto *pc_rval = imm_rval(cpu.pc, false);

#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {gcc_jit_context_new_string_literal(
      context, (cpu.asm_string + "\n").c_str())};
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  1, args));
#endif

  // Increment instruction count
  gcc_jit_block_add_assignment_op(block, nullptr, icount,
                                  GCC_JIT_BINARY_OP_PLUS, parent->const_1_rval);

  // Add PC to target map
  cpu.pc_target_map[cpu.pc] = index;

  // Push to vector of blocks/cases
  block_vector.push_back(BlockInfo{
      .target_pc = cpu.pc,
      .block = block,
      .branch_block = false,
      .initial_taken = false,
  });
  case_vector.push_back(
      gcc_jit_context_new_case(context, pc_rval, pc_rval, block));
}

auto GCCJIT::postlude_branch(CPU &cpu, gcc_jit_block *block, bool initial_taken,
                             reg_t pc_taken, reg_t pc_not_taken) -> void {

  last_rel = false;
  has_branches = true;

  // This needs to be a constant value, so the rval needs to be created like
  // this
  auto *pc_rval = imm_rval(cpu.pc, false);

#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {gcc_jit_context_new_string_literal(
      context, (cpu.asm_string + "\n").c_str())};
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  1, args));
#endif

  // Increment instruction count
  gcc_jit_block_add_assignment_op(block, nullptr, parent->icount_lval,
                                  GCC_JIT_BINARY_OP_PLUS, parent->const_1_rval);

  // Add PC to target map
  cpu.pc_target_map[cpu.pc] = index;

  // Push to vector of blocks/cases
  block_vector.push_back(BlockInfo{
      .target_pc = cpu.pc,
      .block = block,
      .branch_block = true,
      .initial_taken = initial_taken,
      .taken_target = pc_taken,
      .not_taken_target = pc_not_taken,
  });
  case_vector.push_back(
      gcc_jit_context_new_case(context, pc_rval, pc_rval, block));
}

// Register + value printing

auto GCCJIT::print_write(gcc_jit_block *block, unsigned const rd) -> void {
  if (rd != zero) {
    auto *format = gcc_jit_context_new_string_literal(
        context, "Write %s <- [ 0x%x | %u | %i ]\n");
    // auto *rd_reg = imm_rval(rd, false);
    auto *rd_reg =
        gcc_jit_context_new_string_literal(context, abi_name_table[rd]);
    auto *rd_uval = reg_rval(rd);
    auto args = std::to_array({format, rd_reg, rd_uval, rd_uval, rd_uval});
    gcc_jit_block_add_eval(
        block, nullptr,
        gcc_jit_context_new_call(context, nullptr, parent->functions.jit_printf,
                                 args.size(), args.data()));
  }
}

auto GCCJIT::print_read_two(gcc_jit_block *block, unsigned const rs1,
                            unsigned const rs2) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      context, "Read x%u -> [ 0x%x | %u | %i ]\nRead "
               "x%u -> [ 0x%x | %u | %i ]\n");
  auto *rs1_reg = imm_rval(rs1, false);
  auto *rs2_reg = imm_rval(rs2, false);
  auto *rs1_uval = reg_rval(rs1);
  auto *rs2_uval = reg_rval(rs2);
  auto args = std::to_array({
      format,
      rs1_reg,
      rs1_uval,
      rs1_uval,
      rs1_uval,
      rs2_reg,
      rs2_uval,
      rs2_uval,
      rs2_uval,
  });
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_read_one(gcc_jit_block *block, unsigned const reg) -> void {
  if (reg != zero) {
    auto *format = gcc_jit_context_new_string_literal(
        context, "Read %s -> [ 0x%x | %u | %i ]\n");
    // auto *rs1_reg = imm_rval(reg, false);
    auto *rs1_reg =
        gcc_jit_context_new_string_literal(context, abi_name_table[reg]);
    auto *rs1_uval = reg_rval(reg);
    auto args = std::to_array({format, rs1_reg, rs1_uval, rs1_uval, rs1_uval});
    gcc_jit_block_add_eval(
        block, nullptr,
        gcc_jit_context_new_call(context, nullptr, parent->functions.jit_printf,
                                 args.size(), args.data()));
  }
}

auto GCCJIT::print_read_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                            gcc_jit_rvalue *mem_addr) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      context, "Read M[0x%x] -> [ 0x%x | %u | %i ]\n");
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_write_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                             gcc_jit_rvalue *mem_addr) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      context, "Write M[0x%x] <- [ 0x%x | %u | %i ]\n");
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_dash(gcc_jit_block *block) -> void {

  auto *format = gcc_jit_context_new_string_literal(context, "==========\n");
  auto args = std::to_array({format});
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

} // namespace gccjit