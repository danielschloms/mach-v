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
#include <jit/gccjit/helpers.hpp>
#include <jit/gccjit/translations.hpp>
#include <libgccjit.h>

namespace gccjit {

#ifdef VERBOSE
#define CPRINTF(...) std::printf(__VA_ARGS__)
#else
#define CPRINTF(...)
#endif

// --- Public function definitions ---

auto translate_nop(GCCJIT &jit, CPU &cpu, reg_t const pc_increment) -> void {
  // This exists solely as a jump target
  // Create a new block
  auto *jit_block = prelude(jit, "nop");

  // (void)pc_increment;
  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_binary(GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                      uint32_t const rs2, uint32_t const rd,
                      gcc_jit_binary_op const op, bool const arith_shift,
                      reg_t const pc_increment) -> void {
  // Create a new block
  auto *jit_block = prelude(jit, "bin");
  jit.dirty[rd] = true;

  // Calculate result
  auto *result_type = arith_shift ? jit.parent->types.signed_reg_type
                                  : jit.parent->types.reg_type;
  auto *jit_result =
      gcc_jit_context_new_binary_op(jit.context, nullptr, op, result_type,
                                    jit.greg_rval(rs1), jit.greg_rval(rs2));

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(jit.context, nullptr, jit_result,
                                             jit.parent->types.reg_type);
  }

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit_result);

  (void)pc_increment;
  // jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_binary_imm(GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                          uint32_t const imm, uint32_t const rd,
                          gcc_jit_binary_op const op, bool const arith_shift,
                          reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "imm_bin");
  jit.dirty[rd] = true;

  // Calculate result
  auto *result_type = arith_shift ? jit.parent->types.signed_reg_type
                                  : jit.parent->types.reg_type;
  auto *jit_result = gcc_jit_context_new_binary_op(
      jit.context, nullptr, op, result_type, jit.greg_rval(rs1),
      jit.imm_rval(imm, false));

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(jit.context, nullptr, jit_result,
                                             jit.parent->types.reg_type);
  }

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit_result);

  // (void)pc_increment;
  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_binary_cmp(GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                          uint32_t const rs2, uint32_t const rd,
                          gcc_jit_comparison const cmp_op, bool const is_signed,
                          reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "bin_cmp");
  jit.dirty[rd] = true;

  // Calculate result
  auto *rs1_rval = jit.cond_signed_greg_rval(rs1, is_signed);
  auto *rs2_rval = jit.cond_signed_greg_rval(rs2, is_signed);

  auto *jit_result = gcc_jit_context_new_comparison(jit.context, nullptr,
                                                    cmp_op, rs1_rval, rs2_rval);

  jit_result = gcc_jit_context_new_cast(jit.context, nullptr, jit_result,
                                        jit.parent->types.reg_type);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit_result);

  (void)pc_increment;
  // jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_binary_imm_cmp(GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                              uint32_t const imm, uint32_t const rd,
                              gcc_jit_comparison const cmp_op,
                              bool const is_signed, reg_t const pc_increment)
    -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "imm_bin_cmp");
  jit.dirty[rd] = true;

  // Calculate result
  auto *rs1_rval = jit.cond_signed_greg_rval(rs1, is_signed);
  auto *imm_rval = jit.imm_rval(imm, is_signed);
  auto *jit_result = gcc_jit_context_new_comparison(jit.context, nullptr,
                                                    cmp_op, rs1_rval, imm_rval);

  jit_result = gcc_jit_context_new_cast(jit.context, nullptr, jit_result,
                                        jit.parent->types.reg_type);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit_result);

  (void)pc_increment;
  // jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

// At the same PC, lui & auicpu.pc will always assign the same value to rd
auto translate_assign(GCCJIT &jit, CPU &cpu, uint32_t const rd,
                      reg_t const value, reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "assign");
  jit.dirty[rd] = true;

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit.imm_rval(value, false));

  (void)pc_increment;
  // jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_load(GCCJIT &jit, CPU &cpu, uint32_t const rd, uint32_t rs1,
                    reg_t const offset, size_t const n_bytes,
                    reg_t const pc_increment, bool const is_signed) -> void {

  // TODO: check illegal address
  auto *jit_block = prelude(jit, "load");
  jit.dirty[rd] = true;

  auto *offset_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, offset);
  auto *address_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_PLUS, jit.parent->types.reg_type,
      jit.greg_rval(rs1), offset_rval);

  auto *rd_ptr_rval = gcc_jit_lvalue_get_address(jit.greg_lval(rd), nullptr);
  // auto *rd_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
  //     jit.context, jit.parent->types.void_ptr_type, cpu.registers.data() +
  //     rd);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  auto args = std::to_array({
      address_rval,
      rd_ptr_rval,
      gcc_jit_context_new_rvalue_from_long(jit.context,
                                           jit.parent->types.u32_type, n_bytes),
      gcc_jit_context_new_rvalue_from_int(jit.context,
                                          jit.parent->types.bool_type,
                                          static_cast<int>(is_signed)),
  });

  gcc_jit_block_add_eval(
      jit_block, nullptr,
      gcc_jit_context_new_call(jit.context, nullptr,
                               jit.parent->functions.jit_mmu_read_to_reg,
                               args.size(), args.data()));

  // (void)pc_increment;
  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_store(GCCJIT &jit, CPU &cpu, uint32_t const rs2,
                     uint32_t const rs1, reg_t const offset,
                     size_t const n_bytes, reg_t const pc_increment) -> void {

  // TODO: check illegal address
  // TODO: change to jit_mmu_write
  auto *jit_block = prelude(jit, "store");
  auto *offset_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->types.reg_type, offset);
  auto *address_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_PLUS, jit.parent->types.reg_type,
      jit.greg_rval(rs1), offset_rval);
  auto *rs2_ptr_rval = gcc_jit_context_new_cast(
      jit.context, nullptr,
      gcc_jit_lvalue_get_address(jit.greg_lval(rs2), nullptr),
      jit.parent->types.void_ptr_type);
  // auto *rs2_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
  //     jit.context, jit.parent->types.void_ptr_type, cpu.registers.data() +
  //     rs2);

  auto args =
      std::to_array({address_rval, rs2_ptr_rval,
                     gcc_jit_context_new_rvalue_from_long(
                         jit.context, jit.parent->types.u32_type, n_bytes)});
  gcc_jit_block_add_eval(
      jit_block, nullptr,
      gcc_jit_context_new_call(jit.context, nullptr,
                               jit.parent->functions.jit_mmu_write, args.size(),
                               args.data()));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // (void)pc_increment;
  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

// Doing the branch operation itself can also be JIT compiled
auto translate_branch(GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                      uint32_t const rs2, reg_t const taken_offset,
                      reg_t const not_taken_offset,
                      gcc_jit_comparison const cmp_op, bool const signed_op,
                      bool const initial_taken) -> void {
  // TODO: rs2 == zero -> beqz/bnez/...
  // Create a new block
  auto *jit_block = prelude(jit, "branch");

  // Calculate branch taken or not
  auto *rs1_rval = jit.cond_signed_greg_rval(rs1, signed_op);
  auto *rs2_rval = jit.cond_signed_greg_rval(rs2, signed_op);

  // Get taken, !taken
  auto *jit_is_branch_taken_rval = jit.to_reg_t(gcc_jit_context_new_comparison(
      jit.context, nullptr, cmp_op, rs1_rval, rs2_rval));

  auto *jit_is_branch_not_taken_rval = gcc_jit_context_new_unary_op(
      jit.context, nullptr, GCC_JIT_UNARY_OP_LOGICAL_NEGATE,
      jit.parent->types.reg_type, jit_is_branch_taken_rval);

  // Offset +simm or +2/+4
  auto *taken_offset_rval = jit.imm_rval(taken_offset, false);
  auto *not_taken_offset_rval = jit.imm_rval(not_taken_offset, false);

  // offset = taken * simm | !taken * [2, 4]
  auto *taken_final_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_MULT, jit.parent->types.reg_type,
      jit_is_branch_taken_rval, taken_offset_rval);

  auto *not_taken_final_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_MULT, jit.parent->types.reg_type,
      jit_is_branch_not_taken_rval, not_taken_offset_rval);

  auto *final_offset_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR,
      jit.parent->types.reg_type, taken_final_rval, not_taken_final_rval);

  // Assign branch target to PC lvalue
  gcc_jit_block_add_assignment_op(jit_block, nullptr, jit.pc_lval(),
                                  GCC_JIT_BINARY_OP_PLUS, final_offset_rval);

  // auto *format =
  //     gcc_jit_context_new_string_literal(jit.context, "T ? %u -> 0x%x\n");
  // auto args = std::to_array({format, jit_is_branch_taken_rval,
  // jit.pc_rval()}); gcc_jit_block_add_eval(
  //     jit_block, nullptr,
  //     gcc_jit_context_new_call(jit.context, nullptr,
  //                              jit.parent->functions.jit_printf, args.size(),
  //                              args.data()));

#ifdef PRINT_ASM
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // postlude(jit, cpu, jit_block);
  postlude_branch(jit, cpu, jit_block, initial_taken, cpu.pc + taken_offset,
                  cpu.pc + not_taken_offset);

#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_jal(GCCJIT &jit, CPU &cpu, uint32_t const rd, reg_t const simm,
                   reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "jal");
  jit.dirty[rd] = true;

  if (rd != zero) {
    // JAL, otherwise just J
    auto *jit_pc_increment_rval = gcc_jit_context_new_rvalue_from_long(
        jit.context, jit.parent->types.reg_type, pc_increment);
    auto *jit_link_pc_rval = gcc_jit_context_new_binary_op(
        jit.context, nullptr, GCC_JIT_BINARY_OP_PLUS,
        jit.parent->types.reg_type, jit.pc_rval(), jit_pc_increment_rval);
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                                 jit_link_pc_rval);
  }

  jit_increment_pc(jit, cpu, jit_block, simm);

  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_jalr(GCCJIT &jit, CPU &cpu, uint32_t const rd,
                    uint32_t const rs1, reg_t const simm,
                    reg_t const pc_increment) -> void {

  // TODO: zero out lowest address bit
  // Create a new block
  auto *jit_block = prelude(jit, "jalr");
  jit.dirty[rd] = true;

  // Offset rs1 + simm
  auto *target_pc_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_PLUS, jit.parent->types.reg_type,
      jit.greg_rval(rs1), jit.imm_rval(simm, false));

  if (rd != zero) {
    // JALR, otherwise just JR
    auto *jit_link_pc_rval = gcc_jit_context_new_binary_op(
        jit.context, nullptr, GCC_JIT_BINARY_OP_PLUS,
        jit.parent->types.reg_type, jit.pc_rval(),
        jit.imm_rval(pc_increment, false));
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                                 jit_link_pc_rval);
  }

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Assign jump target to PC lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.pc_lval(),
                               target_pc_rval);

  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_div(GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                   uint32_t const rs2, uint32_t const rd,
                   gcc_jit_binary_op const op, bool const is_signed) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "div");
  jit.dirty[rd] = true;

  // Branchless solution:
  // Check if divisor is 0, increment by one if it is, multiply both the
  // computed solution and the zero solution with the zero check bool, then
  // logical or or add the solutions.
  // int divisor = X[rs1];
  // int dividend = X[rs2];
  // bool zdiv = divisor == 0;
  // divisor += zdiv;
  // int res = (dividend / divisor) * !zdiv | static_solution * zdiv;
  auto *result_type = jit.cond_signed_reg_t(is_signed);

  // Check if we have a division by zero
  auto *zero_div =
      jit.to_cond_signed_reg_t(gcc_jit_context_new_comparison(
                                   jit.context, nullptr, GCC_JIT_COMPARISON_EQ,
                                   jit.cond_signed_greg_rval(rs2, is_signed),
                                   jit.imm_rval(0, is_signed)),
                               is_signed);

  auto *zero_div_neg = gcc_jit_context_new_unary_op(
      jit.context, nullptr, GCC_JIT_UNARY_OP_LOGICAL_NEGATE, result_type,
      zero_div);

  // Add this check to the divisor, so no exception can occur on hosts that trap
  // on division by zero
  auto *divisor_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_PLUS, result_type,
      jit.cond_signed_greg_rval(rs2, is_signed), zero_div);

  // Calculate result
  gcc_jit_rvalue *zdiv_result = nullptr;
  switch (op) {
  case GCC_JIT_BINARY_OP_DIVIDE:
    zdiv_result = jit.imm_rval(-1, is_signed);
    break;
  case GCC_JIT_BINARY_OP_MODULO:
    zdiv_result = jit.cond_signed_greg_rval(rs1, is_signed);
    break;
  default:
    zdiv_result = jit.imm_rval(0, is_signed);
    CPRINTF("[JIT - Division] Warning, this function is meant for division "
            "and remainder, zero division result set to 0\n");
    break;
  }

  // If zero_div is true, this result will be used
  zdiv_result = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_MULT, result_type, zdiv_result,
      zero_div);

  auto *regular_result = gcc_jit_context_new_binary_op(
      jit.context, nullptr, op, result_type,
      jit.cond_signed_greg_rval(rs1, is_signed), divisor_rval);

  // This result will be used if not dividing by zero
  regular_result = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_MULT, result_type, regular_result,
      zero_div_neg);

  auto *final_result = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_PLUS, result_type, regular_result,
      zdiv_result);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit.to_reg_t(final_result));

  // jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_mulh(GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                    uint32_t const rs2, uint32_t const rd,
                    bool const signed_rs1, bool const signed_rs2) -> void {

  // TODO: Fix, check out decoder/interpreted version!
  // Create a new block
  auto *jit_block = prelude(jit, "mulh");
  jit.dirty[rd] = true;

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
      jit.context, nullptr, GCC_JIT_BINARY_OP_MULT, jit.parent->types.u64_type,
      jit.to_64_t(jit.cond_signed_greg_rval(rs1, signed_rs1), signed_rs1),
      jit.to_64_t(jit.cond_signed_greg_rval(rs2, signed_rs2), signed_rs2));

  // Shift out lower 32 bits and assign to rd
  auto *shift = jit.to_64_t(jit.imm_rval(32, false), false);
  auto *shifted_result = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_RSHIFT,
      jit.parent->types.u64_type, wide_result, shift);
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit.to_reg_t(shifted_result));
#endif

  // jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_ecall(GCCJIT &jit, CPU &cpu, uint32_t const xtvec_csr,
                     uint32_t const xcause_csr, reg_t const code) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "exception");

  // Write cause CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(xcause_csr),
                               jit.imm_rval(code, false));

  // Write mepc CSR
  // TODO: check if this works
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(mepc),
                               jit.pc_rval());

  // Jump to exception handler
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.pc_lval(),
                               jit.csr_rval(xtvec_csr));

  postlude(jit, cpu, jit_block);
#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_csr_jump(GCCJIT &jit, CPU &cpu, uint32_t const csr) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "jump_csr");

  // Assign jump target to PC lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.pc_lval(),
                               jit.csr_rval(csr));

  postlude(jit, cpu, jit_block);
#ifdef PRINT_RW
  jit_print_dash(jit, jit_block);
#endif
}

auto translate_csrrw(GCCJIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
                     uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrw");
  jit.dirty[rd] = true;

  // Save CSR value
  auto *tmp = gcc_jit_function_new_local(
      jit.function, nullptr, jit.parent->types.reg_type, "tmp_csrrw");
  gcc_jit_block_add_assignment(jit_block, nullptr, tmp, jit.csr_rval(csr));

  // Move rs1 value into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                               jit.greg_rval(rs1));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move saved temporary into rd
  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                                 gcc_jit_lvalue_as_rvalue(tmp));
  }

  // jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrs(GCCJIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
                     uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrs");
  jit.dirty[rd] = true;

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR,
      jit.parent->types.reg_type, jit.csr_rval(csr), jit.greg_rval(rs1));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit.csr_rval(csr));

  // Move masking result into CSR
  if (rs1 != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                                 result_rval);
  }

  // jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrc(GCCJIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
                     uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrc");
  jit.dirty[rd] = true;

  // Compute masking result
  // Note: high bits in rs1 are to be cleared in the CSR, i.e. C[csr] &= ~X[rs1]
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND,
      jit.parent->types.reg_type, jit.csr_rval(csr),
      gcc_jit_context_new_unary_op(
          jit.context, nullptr, GCC_JIT_UNARY_OP_BITWISE_NEGATE,
          jit.parent->types.reg_type, jit.greg_rval(rs1)));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit.csr_rval(csr));

  // Move masking result into CSR
  if (rs1 != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                                 result_rval);
  }

  // jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrwi(GCCJIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                      uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrwi");
  jit.dirty[rd] = true;

  // Move CSR value into rd
  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                                 jit.csr_rval(csr));
  }

  // Move imm into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                               jit.imm_rval(imm, false));

  // jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrsi(GCCJIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                      uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrsi");
  jit.dirty[rd] = true;

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR,
      jit.parent->types.reg_type, jit.csr_rval(csr), jit.imm_rval(imm, false));

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit.csr_rval(csr));

  // Move move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                               result_rval);

  // jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrci(GCCJIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                      uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrc");
  jit.dirty[rd] = true;

  // Compute masking result
  // Note: high bits in rs1 are to be cleared in the CSR, i.e. C[csr] &= ~X[rs1]
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND,
      jit.parent->types.reg_type, jit.csr_rval(csr),
      gcc_jit_context_new_unary_op(
          jit.context, nullptr, GCC_JIT_UNARY_OP_BITWISE_NEGATE,
          jit.parent->types.reg_type, jit.imm_rval(imm, false)));

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.greg_lval(rd),
                               jit.csr_rval(csr));

  // Move move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                               result_rval);

  // jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}
} // namespace gccjit