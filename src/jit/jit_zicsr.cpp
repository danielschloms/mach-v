/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements relevant JIT translation functions for the RISC-V
 * "Zicsr" extension.
 */

#include <architecture/architecture.hpp>
#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <jit/jit.hpp>
#include <jit/jit_helpers.hpp>
#include <libgccjit.h>

auto jit_csrrw(JIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
               uint32_t const rd) -> void {

  // TODO(decoder): rd zero will cause a NOP instead

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "csrrw");

  // Save CSR value
  auto *tmp = gcc_jit_function_new_local(jit.function, NULL,
                                         jit.parent->reg_type, "tmp_csrrw");
  gcc_jit_block_add_assignment(jit_block, NULL, tmp, jit.csr_rval(csr));

  // Move rs1 value into CSR
  gcc_jit_block_add_assignment(jit_block, NULL, jit.csr_lval(csr),
                               jit.reg_rval(rs1));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move saved temporary into rd
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                               gcc_jit_lvalue_as_rvalue(tmp));

  jit_increment_pc(jit, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_csrrs(JIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
               uint32_t const rd) -> void {

  // TODO(decoder): rs1 zero will cause a NOP instead

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "csrrs");

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_BITWISE_OR, jit.parent->reg_type,
      jit.csr_rval(csr), jit.reg_rval(rs1));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                               jit.csr_rval(csr));

  // Move move C[csr] [OR | AND] X[rs1] into CSR
  gcc_jit_block_add_assignment(jit_block, NULL, jit.csr_lval(csr), result_rval);

  jit_increment_pc(jit, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_csrrc(JIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
               uint32_t const rd) -> void {

  // TODO(decoder): rs1 zero will cause a NOP instead!

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "csrrc");

  // Compute masking result
  // Note: high bits in rs1 are to be cleared in the CSR, i.e. C[csr] &= ~X[rs1]
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_BITWISE_AND, jit.parent->reg_type,
      jit.csr_rval(csr),
      gcc_jit_context_new_unary_op(jit.context, NULL,
                                   GCC_JIT_UNARY_OP_BITWISE_NEGATE,
                                   jit.parent->reg_type, jit.reg_rval(rs1)));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                               jit.csr_rval(csr));

  // Move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, NULL, jit.csr_lval(csr), result_rval);

  jit_increment_pc(jit, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_csrrwi(JIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                uint32_t const rd) -> void {

  // TODO(decoder): rd zero will cause a NOP instead

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "csrrwi");

  // Move CSR value into rd
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                               jit.csr_rval(csr));

  // Move imm into CSR
  gcc_jit_block_add_assignment(jit_block, NULL, jit.csr_lval(csr),
                               jit.imm_rval(imm, false));

  jit_increment_pc(jit, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_csrrsi(JIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                uint32_t const rd) -> void {

  // TODO(decoder): imm zero will cause a NOP instead!

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "csrrsi");

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_BITWISE_OR, jit.parent->reg_type,
      jit.csr_rval(csr), jit.imm_rval(imm, false));

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                               jit.csr_rval(csr));

  // Move move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, NULL, jit.csr_lval(csr), result_rval);

  jit_increment_pc(jit, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto jit_csrrci(JIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                uint32_t const rd) -> void {

  // TODO(decoder): rd zero will cause a NOP instead!

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "csrrc");

  // Compute masking result
  // Note: high bits in rs1 are to be cleared in the CSR, i.e. C[csr] &= ~X[rs1]
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_BITWISE_AND, jit.parent->reg_type,
      jit.csr_rval(csr),
      gcc_jit_context_new_unary_op(
          jit.context, NULL, GCC_JIT_UNARY_OP_BITWISE_NEGATE,
          jit.parent->reg_type, jit.imm_rval(imm, false)));

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, NULL, jit.reg_lval(rd),
                               jit.csr_rval(csr));

  // Move move C[csr] [OR | AND] X[rs1] into CSR
  gcc_jit_block_add_assignment(jit_block, NULL, jit.csr_lval(csr), result_rval);

  jit_increment_pc(jit, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}