/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements relevant JIT translation functions for the RISC-V
 * "I" base instruction set, as well as the "M" extension.
 */

#include <architecture/architecture.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <decoder/decoder.hpp>
#include <jit/jit.hpp>
#include <jit/jit_helpers.hpp>
#include <libgccjit.h>

// --- Public function definitions ---

auto jit_nop(JIT &jit, CPU &cpu, reg_t const pc_increment) -> void {
  // This exists solely as a jump target
  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "nop");
  jit_increment_pc(jit, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
}

auto jit_binary_op(JIT &jit, CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                   uint32_t const rd, gcc_jit_binary_op const op,
                   bool const arith_shift, reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "bin");

  // Calculate result
  auto *result_type =
      arith_shift ? jit.parent->signed_reg_type : jit.parent->reg_type;
  auto *jit_result = gcc_jit_context_new_binary_op(
      jit.context, NULL, op, result_type, jit.reg_rval(rs1), jit.reg_rval(rs2));

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(jit.context, NULL, jit_result,
                                             jit.parent->reg_type);
  }

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd), jit_result);

  jit_increment_pc(jit, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_imm_binary_op(JIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const imm, uint32_t const rd,
                       gcc_jit_binary_op const op, bool const arith_shift,
                       reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "imm_bin");

  // Calculate result
  auto *result_type =
      arith_shift ? jit.parent->signed_reg_type : jit.parent->reg_type;
  auto *jit_result = gcc_jit_context_new_binary_op(
      jit.context, NULL, op, result_type, jit.reg_rval(rs1),
      jit.imm_rval(imm, false));

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(jit.context, NULL, jit_result,
                                             jit.parent->reg_type);
  }

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd), jit_result);

  jit_increment_pc(jit, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_binary_cmp_op(JIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const rs2, uint32_t const rd,
                       gcc_jit_comparison const cmp_op, bool const signed_op,
                       reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "bin_cmp");

  // Calculate result
  auto *rs1_rval = jit.cond_signed_reg_rval(rs1, signed_op);
  auto *rs2_rval = jit.cond_signed_reg_rval(rs2, signed_op);

  auto *jit_result = gcc_jit_context_new_comparison(jit.context, NULL, cmp_op,
                                                    rs1_rval, rs2_rval);

  jit_result = gcc_jit_context_new_cast(jit.context, NULL, jit_result,
                                        jit.parent->reg_type);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd), jit_result);

  jit_increment_pc(jit, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_imm_binary_cmp_op(JIT &jit, CPU &cpu, uint32_t const rs1,
                           uint32_t const imm, uint32_t const rd,
                           gcc_jit_comparison const cmp_op,
                           bool const signed_op,
                           reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "imm_bin_cmp");

  // Calculate result
  auto *rs1_rval = jit.cond_signed_reg_rval(rs1, signed_op);
  auto *imm_rval = jit.imm_rval(imm, signed_op);
  auto *jit_result = gcc_jit_context_new_comparison(jit.context, NULL, cmp_op,
                                                    rs1_rval, imm_rval);

  jit_result = gcc_jit_context_new_cast(jit.context, NULL, jit_result,
                                        jit.parent->reg_type);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd), jit_result);

  jit_increment_pc(jit, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

// At the same PC, lui & auicpu.pc will always assign the same value to rd
auto jit_static_assignment(JIT &jit, CPU &cpu, uint32_t const rd,
                           reg_t const value,
                           reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "assign");

  // Calculate result
  auto *jit_result = gcc_jit_context_new_rvalue_from_int(
      jit.context, jit.parent->reg_type, value);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd), jit_result);

  jit_increment_pc(jit, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_load(JIT &jit, CPU &cpu, uint32_t const rd, uint32_t rs1,
              reg_t const offset, size_t const n_bytes,
              reg_t const pc_increment) -> void {

  // TODO: check illegal address
  auto *jit_block = prelude(jit, cpu.pc, "load");

  auto *offset_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->reg_type, offset);
  auto *address_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->reg_type,
      jit.reg_rval(rs1), offset_rval);
  auto *rd_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->void_ptr_type, cpu.registers.data() + rd);

  auto args = std::to_array({address_rval, rd_ptr_rval,
                             gcc_jit_context_new_rvalue_from_long(
                                 jit.context, jit.parent->u32_type, n_bytes)});
  gcc_jit_block_add_eval(jit_block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
                                                  jit.parent->jit_mmu_read,
                                                  args.size(), args.data()));

  // auto *offset_rval = gcc_jit_context_new_rvalue_from_long(
  //     jit.context, jit.parent->uintptr_type,
  //     static_cast<intptr_t>(static_cast<signed_reg_t>(offset)));

  // auto *rs1_uintptr_rval = gcc_jit_context_new_cast(
  //     jit.context, NULL, jit.reg_rval(rs1), jit.parent->uintptr_type);

  // // Calculate address offset from memory (host)
  // auto *mem_offset_rval = gcc_jit_context_new_binary_op(
  //     jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->uintptr_type,
  //     rs1_uintptr_rval, offset_rval);

  // auto *jit_mem_addr_rval = gcc_jit_context_new_binary_op(
  //     jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->uintptr_type,
  //     jit.parent->jit_mem_base_reg_t_rval, mem_offset_rval);

  // switch (n_bytes) {
  // case 1:
  //   jit_mem_addr_rval = gcc_jit_context_new_bitcast(
  //       jit.context, NULL, jit_mem_addr_rval, jit.parent->u8_ptr_type);
  //   break;
  // case bytes_hword:
  //   jit_mem_addr_rval = gcc_jit_context_new_bitcast(
  //       jit.context, NULL, jit_mem_addr_rval, jit.parent->u16_ptr_type);
  //   break;
  // case bytes_word:
  //   jit_mem_addr_rval = gcc_jit_context_new_bitcast(
  //       jit.context, NULL, jit_mem_addr_rval, jit.parent->u32_ptr_type);
  //   break;
  // default:
  //   std::printf("[JIT - load] Error, illegal load width\n");
  //   std::exit(EXIT_FAILURE);
  //   break;
  // }

  // auto *jit_mem_lval = gcc_jit_rvalue_dereference(jit_mem_addr_rval, NULL);
  // auto *jit_result = gcc_jit_lvalue_as_rvalue(jit_mem_lval);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  // jit_print_read_mem(jit, jit_block, jit_result, mem_offset_rval);
#endif

  // Assign result to rd lvalue
  // gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
  //                              gcc_jit_context_new_cast(jit.context, NULL,
  //                                                       jit_result,
  //                                                       jit.parent->reg_type));

  jit_increment_pc(jit, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_store(JIT &jit, CPU &cpu, uint32_t const rs2, uint32_t const rs1,
               reg_t const offset, size_t const n_bytes,
               reg_t const pc_increment) -> void {

  // TODO: check illegal address
  // TODO: change to jit_mmu_write
  auto *jit_block = prelude(jit, cpu.pc, "store");

  auto *offset_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->uintptr_type,
      static_cast<int64_t>(static_cast<signed_reg_t>(offset)));

  auto *rs1_uintptr_rval = gcc_jit_context_new_cast(
      jit.context, NULL, jit.reg_rval(rs1), jit.parent->uintptr_type);

  // Calculate address offset from memory (host)
  auto *mem_offset_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->uintptr_type,
      rs1_uintptr_rval, offset_rval);

  auto *jit_mem_addr_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->uintptr_type,
      jit.parent->jit_mem_base_reg_t_rval, mem_offset_rval);

  auto *result_type = jit.parent->u8_type;

  switch (n_bytes) {
  case 1:
    jit_mem_addr_rval = gcc_jit_context_new_bitcast(
        jit.context, NULL, jit_mem_addr_rval, jit.parent->u8_ptr_type);
    break;
  case bytes_hword:
    result_type = jit.parent->u16_type;
    jit_mem_addr_rval = gcc_jit_context_new_bitcast(
        jit.context, NULL, jit_mem_addr_rval, jit.parent->u16_ptr_type);
    break;
  case bytes_word:
    result_type = jit.parent->u32_type;
    jit_mem_addr_rval = gcc_jit_context_new_bitcast(
        jit.context, NULL, jit_mem_addr_rval, jit.parent->u32_ptr_type);
    break;
  default:
    std::printf("(C_GCCJIT) Illegal store width\n");
    std::exit(EXIT_FAILURE);
    break;
  }

  auto *jit_mem_lval = gcc_jit_rvalue_dereference(jit_mem_addr_rval, NULL);
  auto *jit_result = gcc_jit_context_new_cast(jit.context, NULL,
                                              jit.reg_rval(rs2), result_type);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_mem_lval, jit_result);

  jit_increment_pc(jit, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write_mem(jit, jit_block, jit_result, mem_offset_rval);
#endif
}

// Doing the branch operation itself can also be JIT compiled
auto jit_branch_op(JIT &jit, CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                   reg_t taken_offset, reg_t not_taken_offset,
                   gcc_jit_comparison const cmp_op,
                   bool const signed_op) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "branch");

  // Calculate branch taken or not
  auto *rs1_rval = jit.cond_signed_reg_rval(rs1, signed_op);
  auto *rs2_rval = jit.cond_signed_reg_rval(rs2, signed_op);

  // Get taken, !taken
  auto *jit_is_branch_taken_rval = jit.to_reg_t(gcc_jit_context_new_comparison(
      jit.context, NULL, cmp_op, rs1_rval, rs2_rval));

  auto *jit_is_branch_not_taken_rval = gcc_jit_context_new_unary_op(
      jit.context, NULL, GCC_JIT_UNARY_OP_LOGICAL_NEGATE, jit.parent->reg_type,
      jit_is_branch_taken_rval);

  // Offset +simm or +2/+4
  auto *taken_offset_rval = jit.imm_rval(taken_offset, false);
  auto *not_taken_offset_rval = jit.imm_rval(not_taken_offset, false);

  // offset = taken * simm | !taken * [2, 4]
  auto *taken_final_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_MULT, jit.parent->reg_type,
      jit_is_branch_taken_rval, taken_offset_rval);

  auto *not_taken_final_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_MULT, jit.parent->reg_type,
      jit_is_branch_not_taken_rval, not_taken_offset_rval);

  auto *final_offset_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_BITWISE_OR, jit.parent->reg_type,
      taken_final_rval, not_taken_final_rval);

  // Assign branch target to PC lvalue
  gcc_jit_block_add_assignment_op(jit_block, NULL, jit.pc_lval(),
                                  GCC_JIT_BINARY_OP_PLUS, final_offset_rval);

  // auto *format =
  //     gcc_jit_context_new_string_literal(jit.context, "T ? %u -> 0x%x\n");
  // auto args = std::to_array({format, jit_is_branch_taken_rval,
  // jit.pc_rval()}); gcc_jit_block_add_eval(jit_block, NULL,
  //                        gcc_jit_context_new_call(jit.context, NULL,
  //                                                 jit.parent->jit_printf,
  //                                                 args.size(), args.data()));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  postlude(jit, cpu, jit_block);
}

auto jit_jal_op(JIT &jit, CPU &cpu, uint32_t const rd, reg_t const simm,
                reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "jal");

  if (rd != zero) {
    // JAL, otherwise just J
    auto *jit_pc_increment_rval = gcc_jit_context_new_rvalue_from_long(
        jit.context, jit.parent->reg_type, pc_increment);
    auto *jit_link_pc_rval = gcc_jit_context_new_binary_op(
        jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->reg_type,
        jit.pc_rval(), jit_pc_increment_rval);
    gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                                 jit_link_pc_rval);
  }

  jit_increment_pc(jit, jit_block, simm);

  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_jalr_op(JIT &jit, CPU &cpu, uint32_t const rd, uint32_t const rs1,
                 reg_t const simm, reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "jalr");

  // Offset rs1 + simm
  auto *target_pc_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->reg_type,
      jit.reg_rval(rs1), jit.imm_rval(simm, false));

  if (rd != zero) {
    // JALR, otherwise just JR
    auto *jit_link_pc_rval = gcc_jit_context_new_binary_op(
        jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->reg_type,
        jit.pc_rval(), jit.imm_rval(pc_increment, false));
    gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                                 jit_link_pc_rval);
  }

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Assign jump target to PC lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit.pc_lval(), target_pc_rval);

  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_div_op(JIT &jit, CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                uint32_t const rd, gcc_jit_binary_op const op,
                bool const is_signed) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "div");

  // Branchless solution:
  // Check if divisor is 0, increment by one if it is, multiply both the
  // computed solution and the zero solution with the zero check bool, then
  // logical or or add the solutions.
  // int divisor = X[rs1];
  // int dividend = X[rs2];
  // bool zdiv = divisor == 0;
  // divisor += zdiv;
  // int res = (dividend / divisor) * !zdiv | static_solution * zdiv;

  // Check if we have a division by zero
  auto *zero_div = jit.to_reg_t(gcc_jit_context_new_comparison(
      jit.context, NULL, GCC_JIT_COMPARISON_EQ, jit.reg_rval(rs2),
      jit.imm_rval(0, false)));

  auto *zero_div_neg = gcc_jit_context_new_unary_op(
      jit.context, NULL, GCC_JIT_UNARY_OP_LOGICAL_NEGATE, jit.parent->reg_type,
      zero_div);

  // Add this check to the divisor, so no exception can occur on hosts that trap
  // on division by zero
  auto *result_type = jit.cond_signed_reg_t(is_signed);
  auto *divisor_rval =
      gcc_jit_context_new_binary_op(jit.context, NULL, GCC_JIT_BINARY_OP_PLUS,
                                    result_type, jit.reg_rval(rs2), zero_div);

  // Calculate result
  gcc_jit_rvalue *zdiv_result;
  switch (op) {
  case GCC_JIT_BINARY_OP_DIVIDE:
    zdiv_result = jit.imm_rval(-1, false);
    break;
  case GCC_JIT_BINARY_OP_MODULO:
    zdiv_result = jit.reg_rval(rs1);
    break;
  default:
    zdiv_result = jit.imm_rval(0, false);
    std::printf("[JIT - Division] Warning, this function is meant for division "
                "and remainder, zero division result set to 0\n");
    break;
  }

  // If zero_div is true, this result will be used
  zdiv_result =
      gcc_jit_context_new_binary_op(jit.context, NULL, GCC_JIT_BINARY_OP_MULT,
                                    result_type, zdiv_result, zero_div);

  auto *regular_result = gcc_jit_context_new_binary_op(
      jit.context, NULL, op, result_type,
      jit.cond_signed_reg_rval(rs1, is_signed), divisor_rval);

  // This result will be used if not dividing by zero
  regular_result =
      gcc_jit_context_new_binary_op(jit.context, NULL, GCC_JIT_BINARY_OP_MULT,
                                    result_type, regular_result, zero_div_neg);

  auto *final_result =
      gcc_jit_context_new_binary_op(jit.context, NULL, GCC_JIT_BINARY_OP_PLUS,
                                    result_type, regular_result, zdiv_result);

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                               jit.to_reg_t(final_result));

  jit_increment_pc(jit, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_mulh_op(JIT &jit, CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                 uint32_t const rd, bool const signed_rs1,
                 bool const signed_rs2) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "mulh");

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
  jit_print_read_one(jit, jit_block, rs2);
#endif

#ifdef RV64
  // TODO: Use Karatsuba algorithm
  std::printf("[JIT - mulh] Error, RV64 version of mulh not implemented\n");
  std::exit(EXIT_FAILURE);
#else // RV32
  // Use 64 bit wide register
  auto *wide_result = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_MULT, jit.parent->u64_type,
      jit.to_64_t(jit.reg_rval(rs1), signed_rs1),
      jit.to_64_t(jit.reg_rval(rs2), signed_rs2));

  // Shift out lower 32 bits and assign to rd
  auto *shift = jit.to_64_t(jit.imm_rval(32, false), false);
  auto *shifted_result =
      gcc_jit_context_new_binary_op(jit.context, NULL, GCC_JIT_BINARY_OP_RSHIFT,
                                    jit.parent->reg_type, wide_result, shift);
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                               shifted_result);
#endif

  jit_increment_pc(jit, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}