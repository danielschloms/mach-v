/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements relevant JIT translation functions for the RISC-V
 * "I" base instruction set, as well as the "M" extension.
 */

#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <decoder/decoder.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>

namespace gccjit {

#ifdef VERBOSE
#define CPRINTF(...) std::printf(__VA_ARGS__)
#else
#define CPRINTF(...)
#endif

// --- Public function definitions ---

auto GCCJIT::translate_nop(CPU &cpu, reg_t const pc_increment) -> void {
  // This exists solely as a jump target
  // Create a new block
  auto *jit_block = prelude("nop");

  postlude_rel(cpu, jit_block, pc_increment);
#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_binary(CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                              uint32_t const rd, gcc_jit_binary_op const op,
                              bool const arith_shift, reg_t const pc_increment)
    -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;
  initial_required[rs2] = true;

  // Create a new block
  auto *jit_block = prelude("bin");

  // Calculate result
  auto *result_type =
      arith_shift ? parent->types.signed_reg_type : parent->types.reg_type;
  auto *jit_result = gcc_jit_context_new_binary_op(
      context, nullptr, op, result_type, greg_rval(rs1), greg_rval(rs2));

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(context, nullptr, jit_result,
                                             parent->types.reg_type);
  }

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd], jit_result);

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_binary_imm(CPU &cpu, uint32_t const rs1,
                                  uint32_t const imm, uint32_t const rd,
                                  gcc_jit_binary_op const op,
                                  bool const arith_shift,
                                  reg_t const pc_increment) -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;

  // Create a new block
  auto *jit_block = prelude("imm_bin");

  // Calculate result
  auto *result_type =
      arith_shift ? parent->types.signed_reg_type : parent->types.reg_type;
  auto *jit_result = gcc_jit_context_new_binary_op(
      context, nullptr, op, result_type, greg_rval(rs1), imm_rval(imm, false));

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(context, nullptr, jit_result,
                                             parent->types.reg_type);
  }

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd], jit_result);

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_binary_cmp(CPU &cpu, uint32_t const rs1,
                                  uint32_t const rs2, uint32_t const rd,
                                  gcc_jit_comparison const cmp_op,
                                  bool const is_signed,
                                  reg_t const pc_increment) -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;
  initial_required[rs2] = true;

  // Create a new block
  auto *jit_block = prelude("bin_cmp");

  // Calculate result
  auto *rs1_rval = cond_signed_greg_rval(rs1, is_signed);
  auto *rs2_rval = cond_signed_greg_rval(rs2, is_signed);

  auto *jit_result = gcc_jit_context_new_comparison(context, nullptr, cmp_op,
                                                    rs1_rval, rs2_rval);

  jit_result = gcc_jit_context_new_cast(context, nullptr, jit_result,
                                        parent->types.reg_type);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd], jit_result);

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_binary_imm_cmp(CPU &cpu, uint32_t const rs1,
                                      uint32_t const imm, uint32_t const rd,
                                      gcc_jit_comparison const cmp_op,
                                      bool const is_signed,
                                      reg_t const pc_increment) -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;

  // Create a new block
  auto *jit_block = prelude("imm_bin_cmp");

  // Calculate result
  auto *rs1_rval = cond_signed_greg_rval(rs1, is_signed);
  auto *jit_imm = imm_rval(imm, is_signed);
  auto *jit_result = gcc_jit_context_new_comparison(context, nullptr, cmp_op,
                                                    rs1_rval, jit_imm);

  jit_result = gcc_jit_context_new_cast(context, nullptr, jit_result,
                                        parent->types.reg_type);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd], jit_result);

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

// At the same PC, lui & auicpu.pc will always assign the same value to rd
auto GCCJIT::translate_assign(CPU &cpu, uint32_t const rd, reg_t const value,
                              reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude("assign");
  dirty[rd] = true;

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                               imm_rval(value, false));

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_load(CPU &cpu, uint32_t const rd, uint32_t rs1,
                            reg_t const offset, size_t const n_bytes,
                            reg_t const pc_increment, bool const is_signed)
    -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;

  // TODO: check illegal address
  auto *jit_block = prelude("load");

  auto *offset_rval = gcc_jit_context_new_rvalue_from_long(
      context, parent->types.reg_type, offset);
  auto *address_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_PLUS, parent->types.reg_type,
      greg_rval(rs1), offset_rval);

  auto *rd_ptr_rval = gcc_jit_lvalue_get_address(guest_regs[rd], nullptr);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  auto args = std::to_array({
      address_rval,
      rd_ptr_rval,
      gcc_jit_context_new_rvalue_from_long(context, parent->types.u32_type,
                                           n_bytes),
      gcc_jit_context_new_rvalue_from_int(context, parent->types.bool_type,
                                          static_cast<int>(is_signed)),
  });

  gcc_jit_block_add_eval(
      jit_block, nullptr,
      gcc_jit_context_new_call(context, nullptr,
                               parent->functions.jit_mmu_read_to_reg,
                               args.size(), args.data()));

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_store(CPU &cpu, uint32_t const rs2, uint32_t const rs1,
                             reg_t const offset, size_t const n_bytes,
                             reg_t const pc_increment) -> void {

  initial_required[rs1] = true;
  initial_required[rs2] = true;

  // TODO: check illegal address
  // TODO: change to jit_mmu_write
  auto *jit_block = prelude("store");
  auto *offset_rval = gcc_jit_context_new_rvalue_from_long(
      context, parent->types.reg_type, offset);
  auto *address_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_PLUS, parent->types.reg_type,
      greg_rval(rs1), offset_rval);
  auto *rs2_ptr_rval = gcc_jit_context_new_cast(
      context, nullptr, gcc_jit_lvalue_get_address(guest_regs[rs2], nullptr),
      parent->types.void_ptr_type);

  auto args = std::to_array({address_rval, rs2_ptr_rval,
                             gcc_jit_context_new_rvalue_from_long(
                                 context, parent->types.u32_type, n_bytes)});
  gcc_jit_block_add_eval(jit_block, nullptr,
                         gcc_jit_context_new_call(
                             context, nullptr, parent->functions.jit_mmu_write,
                             args.size(), args.data()));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

// Doing the branch operation itself can also be JIT compiled
auto GCCJIT::translate_branch(CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                              reg_t const taken_offset,
                              reg_t const not_taken_offset,
                              gcc_jit_comparison const cmp_op,
                              bool const signed_op, bool const initial_taken)
    -> void {

  initial_required[rs1] = true;
  initial_required[rs2] = true;

  // TODO: rs2 == zero -> beqz/bnez/...
  // Create a new block
  auto *jit_block = prelude("branch");

  // Calculate branch taken or not
  auto *rs1_rval = cond_signed_greg_rval(rs1, signed_op);
  auto *rs2_rval = cond_signed_greg_rval(rs2, signed_op);

  // Get taken, !taken
  auto *jit_is_branch_taken_rval = to_reg_t(gcc_jit_context_new_comparison(
      context, nullptr, cmp_op, rs1_rval, rs2_rval));

  auto *jit_is_branch_not_taken_rval = gcc_jit_context_new_unary_op(
      context, nullptr, GCC_JIT_UNARY_OP_LOGICAL_NEGATE, parent->types.reg_type,
      jit_is_branch_taken_rval);

  auto const taken_pc = cpu.pc + taken_offset;
  auto const not_taken_pc = cpu.pc + not_taken_offset;

  auto *final_taken = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_MULT, parent->types.reg_type,
      jit_is_branch_taken_rval, imm_rval(taken_pc, false));

  auto *final_not_taken = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_MULT, parent->types.reg_type,
      jit_is_branch_not_taken_rval, imm_rval(not_taken_pc, false));

  auto *final_pc = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR, parent->types.reg_type,
      final_taken, final_not_taken);

  // Assign branch target to PC lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, parent->pc_lval, final_pc);

  // auto *format = gcc_jit_context_new_string_literal(
  //     context, "T ? %u -> 0x%x, foff 0x%x\n");
  // auto args = std::to_array(
  //     {format, jit_is_branch_taken_rval, gcc_jit_lvalue_as_rvalue(parent->pc_lval), final_offset_rval});
  // gcc_jit_block_add_eval(
  //     jit_block, nullptr,
  //     gcc_jit_context_new_call(context, nullptr,
  //                              parent->functions.jit_printf, args.size(),
  //                              args.data()));

#ifdef PRINT_ASM
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  postlude_branch(cpu, jit_block, initial_taken, taken_pc, not_taken_pc);

#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_jal(CPU &cpu, uint32_t const rd, reg_t const simm,
                           reg_t const pc_increment) -> void {

  dirty[rd] = true;

  // Create a new block
  auto *jit_block = prelude("jal");

  if (rd != zero) {
    // JAL, otherwise just J
    auto const link_pc = cpu.pc + pc_increment;
    gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                                 imm_rval(link_pc, false));
  }

  postlude_rel(cpu, jit_block, simm);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_jalr(CPU &cpu, uint32_t const rd, uint32_t const rs1,
                            reg_t const simm, reg_t const pc_increment)
    -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;

  // TODO: zero out lowest address bit
  // Create a new block
  auto *jit_block = prelude("jalr");

  // Offset rs1 + simm
  auto *target_pc_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_PLUS, parent->types.reg_type,
      greg_rval(rs1), imm_rval(simm, false));

  if (rd != zero) {
    // JALR, otherwise just JR
    auto const link_pc = cpu.pc + pc_increment;
    gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                                 imm_rval(link_pc, false));
  }

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Assign jump target to PC lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, parent->pc_lval,
                               target_pc_rval);

  postlude_abs(cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_div(CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                           uint32_t const rd, gcc_jit_binary_op const op,
                           bool const is_signed) -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;
  initial_required[rs2] = true;

  // Create a new block
  auto *jit_block = prelude("div");

  // Branchless solution:
  // Check if divisor is 0, increment by one if it is, multiply both the
  // computed solution and the zero solution with the zero check bool, then
  // logical or or add the solutions.
  // int divisor = X[rs1];
  // int dividend = X[rs2];
  // bool zdiv = divisor == 0;
  // divisor += zdiv;
  // int res = (dividend / divisor) * !zdiv | static_solution * zdiv;
  auto *result_type = cond_signed_reg_t(is_signed);

  // Check if we have a division by zero
  auto *zero_div = to_cond_signed_reg_t(
      gcc_jit_context_new_comparison(context, nullptr, GCC_JIT_COMPARISON_EQ,
                                     cond_signed_greg_rval(rs2, is_signed),
                                     imm_rval(0, is_signed)),
      is_signed);

  auto *zero_div_neg = gcc_jit_context_new_unary_op(
      context, nullptr, GCC_JIT_UNARY_OP_LOGICAL_NEGATE, result_type, zero_div);

  // Add this check to the divisor, so no exception can occur on hosts that trap
  // on division by zero
  auto *divisor_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_PLUS, result_type,
      cond_signed_greg_rval(rs2, is_signed), zero_div);

  // Calculate result
  gcc_jit_rvalue *zdiv_result = nullptr;
  switch (op) {
  case GCC_JIT_BINARY_OP_DIVIDE:
    zdiv_result = imm_rval(-1, is_signed);
    break;
  case GCC_JIT_BINARY_OP_MODULO:
    zdiv_result = cond_signed_greg_rval(rs1, is_signed);
    break;
  default:
    zdiv_result = imm_rval(0, is_signed);
    CPRINTF("[JIT - Division] Warning, this function is meant for division "
            "and remainder, zero division result set to 0\n");
    break;
  }

  // If zero_div is true, this result will be used
  zdiv_result =
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_MULT,
                                    result_type, zdiv_result, zero_div);

  auto *regular_result = gcc_jit_context_new_binary_op(
      context, nullptr, op, result_type, cond_signed_greg_rval(rs1, is_signed),
      divisor_rval);

  // This result will be used if not dividing by zero
  regular_result =
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_MULT,
                                    result_type, regular_result, zero_div_neg);

  auto *final_result =
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                    result_type, regular_result, zdiv_result);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                               to_reg_t(final_result));

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_mulh(CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                            uint32_t const rd, bool const signed_rs1,
                            bool const signed_rs2) -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;
  initial_required[rs2] = true;

  // TODO: Fix, check out decoder/interpreted version!
  // Create a new block
  auto *jit_block = prelude("mulh");

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

#ifdef RV64
  CPRINTF("[JIT - mulh] Error, RV64 version of mulh not implemented\n");
  std::exit(EXIT_FAILURE);
#else // RV32
  // Use 64 bit wide register
  auto *wide_result = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_MULT, parent->types.u64_type,
      to_64_t(cond_signed_greg_rval(rs1, signed_rs1), signed_rs1),
      to_64_t(cond_signed_greg_rval(rs2, signed_rs2), signed_rs2));

  // Shift out lower 32 bits and assign to rd
  auto *shift = to_64_t(imm_rval(32, false), false);
  auto *shifted_result =
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_RSHIFT,
                                    parent->types.u64_type, wide_result, shift);
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                               to_reg_t(shifted_result));
#endif

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_ecall(CPU &cpu, uint32_t const xtvec_csr,
                             uint32_t const xcause_csr, reg_t const code)
    -> void {

  // Create a new block
  auto *jit_block = prelude("exception");

  // Write cause CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(xcause_csr),
                               imm_rval(code, false));

  // Write mepc CSR
  // TODO: check if this works
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(mepc),
                               imm_rval(cpu.pc, false));

  // Jump to exception handler
  gcc_jit_block_add_assignment(jit_block, nullptr, parent->pc_lval,
                               csr_rval(xtvec_csr));

  postlude_abs(cpu, jit_block);
#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_csr_jump(CPU &cpu, uint32_t const csr) -> void {

  // Create a new block
  auto *jit_block = prelude("jump_csr");

  // Assign jump target to PC lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, parent->pc_lval,
                               csr_rval(csr));

  postlude_abs(cpu, jit_block);
#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

auto GCCJIT::translate_csrrw(CPU &cpu, uint32_t const rs1, reg_t const csr,
                             uint32_t const rd) -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;

  // Create a new block
  auto *jit_block = prelude("csrrw");

  // Save CSR value
  auto *tmp = gcc_jit_function_new_local(function, nullptr,
                                         parent->types.reg_type, "tmp_csrrw");
  gcc_jit_block_add_assignment(jit_block, nullptr, tmp, csr_rval(csr));

  // Move rs1 value into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr),
                               greg_rval(rs1));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move saved temporary into rd
  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                                 gcc_jit_lvalue_as_rvalue(tmp));
  }

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrs(CPU &cpu, uint32_t const rs1, reg_t const csr,
                             uint32_t const rd) -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;

  // Create a new block
  auto *jit_block = prelude("csrrs");

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR, parent->types.reg_type,
      csr_rval(csr), greg_rval(rs1));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                               csr_rval(csr));

  // Move masking result into CSR
  if (rs1 != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr),
                                 result_rval);
  }

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrc(CPU &cpu, uint32_t const rs1, reg_t const csr,
                             uint32_t const rd) -> void {

  dirty[rd] = true;
  initial_required[rs1] = true;

  // Create a new block
  auto *jit_block = prelude("csrrc");

  // Compute masking result
  // Note: high bits in rs1 are to be cleared in the CSR, i.e. C[csr] &= ~X[rs1]
  auto *result_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, parent->types.reg_type,
      csr_rval(csr),
      gcc_jit_context_new_unary_op(context, nullptr,
                                   GCC_JIT_UNARY_OP_BITWISE_NEGATE,
                                   parent->types.reg_type, greg_rval(rs1)));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                               csr_rval(csr));

  // Move masking result into CSR
  if (rs1 != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr),
                                 result_rval);
  }

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrwi(CPU &cpu, reg_t const imm, reg_t const csr,
                              uint32_t const rd) -> void {

  dirty[rd] = true;

  // Create a new block
  auto *jit_block = prelude("csrrwi");

  // Move CSR value into rd
  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                                 csr_rval(csr));
  }

  // Move imm into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr),
                               imm_rval(imm, false));

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrsi(CPU &cpu, reg_t const imm, reg_t const csr,
                              uint32_t const rd) -> void {

  dirty[rd] = true;

  // Create a new block
  auto *jit_block = prelude("csrrsi");

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR, parent->types.reg_type,
      csr_rval(csr), imm_rval(imm, false));

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                               csr_rval(csr));

  // Move move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr), result_rval);

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrci(CPU &cpu, reg_t const imm, reg_t const csr,
                              uint32_t const rd) -> void {

  dirty[rd] = true;

  // Create a new block
  auto *jit_block = prelude("csrrc");

  // Compute masking result
  // Note: high bits in rs1 are to be cleared in the CSR, i.e. C[csr] &= ~X[rs1]
  auto *result_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, parent->types.reg_type,
      csr_rval(csr),
      gcc_jit_context_new_unary_op(
          context, nullptr, GCC_JIT_UNARY_OP_BITWISE_NEGATE,
          parent->types.reg_type, imm_rval(imm, false)));

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, guest_regs[rd],
                               csr_rval(csr));

  // Move move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr), result_rval);

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}
} // namespace gccjit