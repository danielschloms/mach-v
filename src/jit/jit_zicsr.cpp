/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements relevant JIT translation functions for the RISC-V
 * "Zicsr" extension.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/helpers.hpp>
#include <libgccjit.h>

auto translate_csrrw(gccjit::GCCJIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
               uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrw");

  // Save CSR value
  auto *tmp = gcc_jit_function_new_local(
      jit.function, nullptr, jit.parent->types.reg_type, "tmp_csrrw");
  gcc_jit_block_add_assignment(jit_block, nullptr, tmp, jit.csr_rval(csr));

  // Move rs1 value into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                               jit.reg_rval(rs1));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move saved temporary into rd
  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.reg_lval(rd),
                                 gcc_jit_lvalue_as_rvalue(tmp));
  }

  jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrs(gccjit::GCCJIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
               uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrs");

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR,
      jit.parent->types.reg_type, jit.csr_rval(csr), jit.reg_rval(rs1));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.reg_lval(rd),
                               jit.csr_rval(csr));

  // Move masking result into CSR
  if (rs1 != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                                 result_rval);
  }

  jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrc(gccjit::GCCJIT &jit, CPU &cpu, uint32_t const rs1, reg_t const csr,
               uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrc");

  // Compute masking result
  // Note: high bits in rs1 are to be cleared in the CSR, i.e. C[csr] &= ~X[rs1]
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND,
      jit.parent->types.reg_type, jit.csr_rval(csr),
      gcc_jit_context_new_unary_op(
          jit.context, nullptr, GCC_JIT_UNARY_OP_BITWISE_NEGATE,
          jit.parent->types.reg_type, jit.reg_rval(rs1)));

#ifdef PRINT_RW
  jit_print_read_one(jit, jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.reg_lval(rd),
                               jit.csr_rval(csr));

  // Move masking result into CSR
  if (rs1 != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                                 result_rval);
  }

  jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrwi(gccjit::GCCJIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrwi");

  // Move CSR value into rd
  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, jit.reg_lval(rd),
                                 jit.csr_rval(csr));
  }

  // Move imm into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                               jit.imm_rval(imm, false));

  jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrsi(gccjit::GCCJIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrsi");

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR,
      jit.parent->types.reg_type, jit.csr_rval(csr), jit.imm_rval(imm, false));

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.reg_lval(rd),
                               jit.csr_rval(csr));

  // Move move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                               result_rval);

  jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}

auto translate_csrrci(gccjit::GCCJIT &jit, CPU &cpu, reg_t const imm, reg_t const csr,
                uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, "csrrc");

  // Compute masking result
  // Note: high bits in rs1 are to be cleared in the CSR, i.e. C[csr] &= ~X[rs1]
  auto *result_rval = gcc_jit_context_new_binary_op(
      jit.context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND,
      jit.parent->types.reg_type, jit.csr_rval(csr),
      gcc_jit_context_new_unary_op(
          jit.context, nullptr, GCC_JIT_UNARY_OP_BITWISE_NEGATE,
          jit.parent->types.reg_type, jit.imm_rval(imm, false)));

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.reg_lval(rd),
                               jit.csr_rval(csr));

  // Move move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, jit.csr_lval(csr),
                               result_rval);

  jit_increment_pc(jit, cpu, jit_block, 4);
  postlude(jit, cpu, jit_block);

#ifdef PRINT_RW
  jit_print_write(jit, jit_block, rd);
#endif
}