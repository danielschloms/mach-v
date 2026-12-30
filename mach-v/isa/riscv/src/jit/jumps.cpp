/**
 * @file
 * @author Daniel Schloms
 * @brief Translation of branches, jumps, traps, and the return from a trap.
 */

#include "comparison.hpp"
#include <architecture/csr.hpp>
#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <architecture/trap.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <isa/block_translator.hpp>
#include <libgccjit.h>

namespace isa {

// Doing the branch operation itself can also be JIT compiled
auto BlockTranslator::translate_branch(CPU &cpu, Cmp const cmp,
                                       uint32_t const rs1, uint32_t const rs2,
                                       reg_t const taken_offset,
                                       reg_t const not_taken_offset,
                                       bool const recorded_taken) -> void {
  auto const cmp_op = comparison(cmp);
  auto const signed_op = is_signed_cmp(cmp);
  auto *jit_block = prelude("branch");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1, rs2}, zero);
#endif

  // The condition is kept in a local: finalize() ends the block with a
  // conditional jump on it (end_branch())
  auto *taken = gcc_jit_function_new_local(
      function, nullptr, parent->types.bool_type, "branch_taken");
  gcc_jit_block_add_assignment(
      jit_block, nullptr, taken,
      gcc_jit_context_new_comparison(context, nullptr, cmp_op,
                                     cond_signed_reg_rval(rs1, signed_op),
                                     cond_signed_reg_rval(rs2, signed_op)));

  // The recorded direction is the likely one: GCC lays out the trace as the
  // fall-through path
  auto *const long_type = parent->types.long_type;
  auto expect_args = std::to_array({
      gcc_jit_context_new_cast(context, nullptr,
                               gcc_jit_lvalue_as_rvalue(taken), long_type),
      gcc_jit_context_new_rvalue_from_long(context, long_type,
                                           recorded_taken ? 1 : 0),
  });
  auto *const likely_taken = gcc_jit_context_new_comparison(
      context, nullptr, GCC_JIT_COMPARISON_NE,
      gcc_jit_context_new_call(context, nullptr,
                               parent->functions.builtin_expect,
                               expect_args.size(), expect_args.data()),
      gcc_jit_context_zero(context, long_type));

  postlude_branch(cpu, jit_block, likely_taken, cpu.pc + taken_offset,
                  cpu.pc + not_taken_offset);
}

auto BlockTranslator::translate_jal(CPU &cpu, uint32_t const rd,
                                    reg_t const simm, reg_t const pc_increment)
    -> void {

  // Create a new block
  auto *jit_block = prelude("jal");
#ifdef PRINT_RW
  trace_registers(jit_block, {}, rd);
#endif

  if (rd != zero) {
    // JAL, otherwise just J
    auto const link_pc = cpu.pc + pc_increment;
    gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                                 imm_rval(link_pc, false));
  }

  postlude_rel(cpu, jit_block, simm);
}

auto BlockTranslator::translate_jalr(CPU &cpu, uint32_t const rd,
                                     uint32_t const rs1, reg_t const simm,
                                     reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude("jalr");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1}, rd);
#endif

  // (rs1 + simm) & ~1
  auto *target_pc_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, parent->types.reg_type,
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                    parent->types.reg_type, reg_rval(rs1),
                                    imm_rval(simm, false)),
      imm_rval(~reg_t{1}, false));

  // The target is kept in a local, as rd may be rs1: finalize() chains to it
  // through the entry table
  auto *const target = gcc_jit_function_new_local(
      function, nullptr, parent->types.reg_type, "jalr_target");
  gcc_jit_block_add_assignment(jit_block, nullptr, target, target_pc_rval);
  gcc_jit_block_add_assignment(jit_block, nullptr, parent->pc_lval,
                               gcc_jit_lvalue_as_rvalue(target));

  if (rd != zero) {
    // JALR, otherwise just JR
    auto const link_pc = cpu.pc + pc_increment;
    gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                                 imm_rval(link_pc, false));
  }

  postlude_abs(cpu, jit_block, gcc_jit_lvalue_as_rvalue(target));
}

auto BlockTranslator::translate_trap(CPU &cpu, reg_t const cause,
                                     reg_t const tval) -> void {
  auto const &types = parent->types;
  auto *jit_block = prelude("trap");

  // take_instruction_trap() reads the PC of the instruction, and sets the one
  // to go to
  gcc_jit_block_add_assignment(jit_block, nullptr, parent->pc_lval,
                               imm_rval(cpu.pc, false));

  auto params =
      std::to_array({types.void_ptr_type, types.reg_type, types.reg_type});
  auto *const type = gcc_jit_context_new_function_ptr_type(
      context, nullptr, types.void_type, params.size(), params.data(), 0);
  auto *const function_ptr = gcc_jit_context_new_rvalue_from_ptr(
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      context, type, reinterpret_cast<void *>(take_instruction_trap));
  auto args = std::to_array(
      {gcc_jit_context_new_rvalue_from_ptr(context, types.void_ptr_type, &cpu),
       imm_rval(cause, false), imm_rval(tval, false)});
  gcc_jit_block_add_eval(
      jit_block, nullptr,
      gcc_jit_context_new_call_through_ptr(context, nullptr, function_ptr,
                                           args.size(), args.data()));

  postlude_abs(cpu, jit_block);
}

auto BlockTranslator::translate_mret(CPU &cpu) -> void {
  auto *reg_type = parent->types.reg_type;
  auto const binary = [&](gcc_jit_binary_op const op, gcc_jit_rvalue *lhs,
                          reg_t const imm) -> gcc_jit_rvalue * {
    return gcc_jit_context_new_binary_op(context, nullptr, op, reg_type, lhs,
                                         imm_rval(imm, false));
  };

  // Create a new block
  auto *jit_block = prelude("mret");

  // As insn_mret(): MIE = MPIE, MPIE = 1, MPP = M
  auto *mie_bit = binary(GCC_JIT_BINARY_OP_BITWISE_AND,
                         binary(GCC_JIT_BINARY_OP_RSHIFT, csr_rval(mstatus),
                                mstatus_mpie - mstatus_mie),
                         mstatus_mie_mask);
  auto *others = binary(GCC_JIT_BINARY_OP_BITWISE_OR,
                        binary(GCC_JIT_BINARY_OP_BITWISE_AND, csr_rval(mstatus),
                               ~mstatus_mie_mask),
                        mstatus_mret_set);
  gcc_jit_block_add_assignment(
      jit_block, nullptr, csr_lval(mstatus),
      gcc_jit_context_new_binary_op(context, nullptr,
                                    GCC_JIT_BINARY_OP_BITWISE_OR, reg_type,
                                    others, mie_bit));

  // Jump to mepc
  gcc_jit_block_add_assignment(jit_block, nullptr, parent->pc_lval,
                               csr_rval(mepc));

  postlude_abs(cpu, jit_block);
}

} // namespace isa
