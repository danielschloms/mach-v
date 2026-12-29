/**
 * @file
 * @author Daniel Schloms
 * @brief Translation of integer operations and comparisons on registers and
 * immediates (I and M extensions).
 */

#include "comparison.hpp"
#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <isa/block_translator.hpp>
#include <libgccjit.h>
#include <machine/config.hpp>
#include <utility>

namespace isa {

namespace {

constexpr auto binary_op(Op const op) -> gcc_jit_binary_op {
  switch (op) {
  case Op::add:
    return GCC_JIT_BINARY_OP_PLUS;
  case Op::sub:
    return GCC_JIT_BINARY_OP_MINUS;
  case Op::and_:
    return GCC_JIT_BINARY_OP_BITWISE_AND;
  case Op::or_:
    return GCC_JIT_BINARY_OP_BITWISE_OR;
  case Op::xor_:
    return GCC_JIT_BINARY_OP_BITWISE_XOR;
  case Op::sll:
    return GCC_JIT_BINARY_OP_LSHIFT;
  case Op::srl:
  case Op::sra:
    return GCC_JIT_BINARY_OP_RSHIFT;
  case Op::mul:
  case Op::mulh:
  case Op::mulhsu:
  case Op::mulhu:
    return GCC_JIT_BINARY_OP_MULT;
  case Op::div:
  case Op::divu:
    return GCC_JIT_BINARY_OP_DIVIDE;
  case Op::rem:
  case Op::remu:
    return GCC_JIT_BINARY_OP_MODULO;
  default:
    std::unreachable();
  }
}

} // namespace

auto BlockTranslator::translate_nop(CPU &cpu, reg_t const pc_increment)
    -> void {
  // This exists solely as a jump target
  // Create a new block
  auto *jit_block = prelude("nop");

  postlude_rel(cpu, jit_block, pc_increment);
}

auto BlockTranslator::translate_op(CPU &cpu, Op const op, uint32_t const rs1,
                                   uint32_t const rs2, uint32_t const rd,
                                   reg_t const pc_increment) -> void {
  if (is_word(op)) {
    translate_word(cpu, op, rs1, rs2, 0, false, rd, pc_increment);
    return;
  }
  switch (op) {
  case Op::mulh:
  case Op::mulhsu:
  case Op::mulhu:
    translate_mulh(cpu, rs1, rs2, rd, op != Op::mulhu, op == Op::mulh);
    return;
  case Op::div:
  case Op::divu:
  case Op::rem:
  case Op::remu:
    // M has no compressed instructions: translate_div assumes 4 bytes
    translate_div(cpu, rs1, rs2, rd, binary_op(op),
                  op == Op::div || op == Op::rem, false);
    return;
  default:
    translate_binary(cpu, rs1, rs2, rd, op, pc_increment);
  }
}

auto BlockTranslator::translate_binary(CPU &cpu, uint32_t const rs1,
                                       uint32_t const rs2, uint32_t const rd,
                                       Op const operation,
                                       reg_t const pc_increment) -> void {
  auto const op = binary_op(operation);
  auto const arith_shift = operation == Op::sra;

  // Create a new block
  auto *jit_block = prelude("bin");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1, rs2}, rd);
#endif

  // Calculate result
  auto *result_type =
      arith_shift ? parent->types.signed_reg_type : parent->types.reg_type;
  // Shifts only use the low log2(XLEN) bits of rs2 (a larger shift amount
  // would be undefined behavior)
  auto *rs2_rval = reg_rval(rs2);
  if (op == GCC_JIT_BINARY_OP_LSHIFT || op == GCC_JIT_BINARY_OP_RSHIFT) {
    rs2_rval = gcc_jit_context_new_binary_op(
        context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, parent->types.reg_type,
        rs2_rval, imm_rval(machine::xlen - 1, false));
  }
  // An arithmetic shift shifts rs1 as a signed value: the operands have to
  // have the type of the operation
  auto *rs1_rval = reg_rval(rs1);
  if (arith_shift) {
    rs1_rval = to_signed_reg_t_bitcast(rs1_rval);
    rs2_rval = to_signed_reg_t_bitcast(rs2_rval);
  }
  auto *jit_result = gcc_jit_context_new_binary_op(
      context, nullptr, op, result_type, rs1_rval, rs2_rval);

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(context, nullptr, jit_result,
                                             parent->types.reg_type);
  }

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), jit_result);

  postlude_rel(cpu, jit_block, pc_increment);
}

auto BlockTranslator::translate_op_imm(CPU &cpu, Op const operation,
                                       uint32_t const rs1, reg_t const imm,
                                       uint32_t const rd,
                                       reg_t const pc_increment) -> void {
  if (is_word(operation)) {
    translate_word(cpu, operation, rs1, zero, imm, true, rd, pc_increment);
    return;
  }
  auto const op = binary_op(operation);
  auto const arith_shift = operation == Op::sra;

  // Create a new block
  auto *jit_block = prelude("imm_bin");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1}, rd);
#endif

  // Calculate result
  auto *result_type =
      arith_shift ? parent->types.signed_reg_type : parent->types.reg_type;
  // An arithmetic shift shifts rs1 as a signed value: the operands have to
  // have the type of the operation
  auto *jit_result = gcc_jit_context_new_binary_op(
      context, nullptr, op, result_type,
      arith_shift ? to_signed_reg_t_bitcast(reg_rval(rs1)) : reg_rval(rs1),
      imm_rval(imm, arith_shift));

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(context, nullptr, jit_result,
                                             parent->types.reg_type);
  }

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), jit_result);

  postlude_rel(cpu, jit_block, pc_increment);
}

auto BlockTranslator::translate_word(CPU &cpu, Op const op, uint32_t const rs1,
                                     uint32_t const rs2, reg_t const imm,
                                     bool const use_imm, uint32_t const rd,
                                     reg_t const pc_increment) -> void {
  auto const base = base_op(op);
  if (is_mul_div(op) && base != Op::mul) {
    translate_div(cpu, rs1, rs2, rd, binary_op(base),
                  base == Op::div || base == Op::rem, true);
    return;
  }

  auto const &types = parent->types;
  auto *jit_block = prelude(use_imm ? "imm_word" : "word");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1, use_imm ? zero : rs2}, rd);
#endif

  // On the low 32 bits of the operands. An arithmetic shift shifts rs1 as a
  // signed value.
  auto const arith_shift = base == Op::sra;
  auto *type = arith_shift ? types.i32_type : types.u32_type;
  auto low_word = [&](gcc_jit_rvalue *value) -> gcc_jit_rvalue * {
    return gcc_jit_context_new_cast(
        context, nullptr,
        gcc_jit_context_new_cast(context, nullptr, value, types.u32_type),
        type);
  };
  auto *lhs = low_word(reg_rval(rs1));
  auto *rhs = low_word(use_imm ? imm_rval(imm, false) : reg_rval(rs2));
  auto const jit_op = binary_op(base);
  if (jit_op == GCC_JIT_BINARY_OP_LSHIFT ||
      jit_op == GCC_JIT_BINARY_OP_RSHIFT) {
    // Shifts only use the low 5 bits of the shift amount
    rhs = gcc_jit_context_new_binary_op(
        context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, type, rhs,
        gcc_jit_context_new_rvalue_from_int(context, type, 31));
  }
  auto *result =
      gcc_jit_context_new_binary_op(context, nullptr, jit_op, type, lhs, rhs);

  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                               sign_extend_word(result));

  postlude_rel(cpu, jit_block, pc_increment);
}

auto BlockTranslator::translate_div(CPU &cpu, uint32_t const rs1,
                                    uint32_t const rs2, uint32_t const rd,
                                    gcc_jit_binary_op const op,
                                    bool const is_signed, bool const word)
    -> void {

  auto const &types = parent->types;

  // Create a new block
  auto *jit_block = prelude(word ? "divw" : "div");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1, rs2}, rd);
#endif

  // Branchless solution:
  // Check if divisor is 0, increment by one if it is, multiply both the
  // computed solution and the zero solution with the zero check bool, then
  // logical or or add the solutions.
  // int divisor = X[rs1];
  // int dividend = X[rs2];
  // bool zdiv = divisor == 0;
  // divisor += zdiv;
  // int res = (dividend / divisor) * !zdiv | static_solution * zdiv;
  auto *const word_type = is_signed ? types.i32_type : types.u32_type;
  auto *result_type = word ? word_type : cond_signed_reg_t(is_signed);
  // The operands: registers, or their low 32 bits
  auto operand = [&](uint32_t const reg) -> gcc_jit_rvalue * {
    if (!word) {
      return cond_signed_reg_rval(reg, is_signed);
    }
    return gcc_jit_context_new_cast(context, nullptr,
                                    gcc_jit_context_new_cast(context, nullptr,
                                                             reg_rval(reg),
                                                             types.u32_type),
                                    result_type);
  };
  auto constant = [&](long const value) -> gcc_jit_rvalue * {
    return gcc_jit_context_new_rvalue_from_long(context, result_type, value);
  };

  // Check if we have a division by zero
  auto *zero_div = gcc_jit_context_new_cast(
      context, nullptr,
      gcc_jit_context_new_comparison(context, nullptr, GCC_JIT_COMPARISON_EQ,
                                     operand(rs2), constant(0)),
      result_type);

  auto *zero_div_neg = gcc_jit_context_new_unary_op(
      context, nullptr, GCC_JIT_UNARY_OP_LOGICAL_NEGATE, result_type, zero_div);

  // Add this check to the divisor, so no exception can occur on hosts that trap
  // on division by zero
  auto *divisor_rval =
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                    result_type, operand(rs2), zero_div);

  if (is_signed) {
    // The most negative value / -1 overflows, which also traps on some hosts.
    // RISC-V defines the results as dividend / 1 and dividend % 1, so in that
    // case divide by -1 + 2 = 1 instead.
    auto const min_value = word ? static_cast<long>(INT32_MIN)
                                : static_cast<long>(static_cast<signed_reg_t>(
                                      reg_t{1} << (machine::xlen - 1)));
    auto *min_dividend =
        gcc_jit_context_new_comparison(context, nullptr, GCC_JIT_COMPARISON_EQ,
                                       operand(rs1), constant(min_value));
    auto *minus_one_divisor = gcc_jit_context_new_comparison(
        context, nullptr, GCC_JIT_COMPARISON_EQ, operand(rs2), constant(-1));
    auto *overflow = gcc_jit_context_new_cast(
        context, nullptr,
        gcc_jit_context_new_binary_op(
            context, nullptr, GCC_JIT_BINARY_OP_LOGICAL_AND,
            parent->types.bool_type, min_dividend, minus_one_divisor),
        result_type);
    auto *overflow_fix = gcc_jit_context_new_binary_op(
        context, nullptr, GCC_JIT_BINARY_OP_LSHIFT, result_type, overflow,
        constant(1));
    divisor_rval =
        gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                      result_type, divisor_rval, overflow_fix);
  }

  // Calculate result: the quotient of a division by zero is -1, the remainder
  // is the dividend
  auto *zdiv_result =
      op == GCC_JIT_BINARY_OP_DIVIDE ? constant(-1) : operand(rs1);

  // If zero_div is true, this result will be used
  zdiv_result =
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_MULT,
                                    result_type, zdiv_result, zero_div);

  auto *regular_result = gcc_jit_context_new_binary_op(
      context, nullptr, op, result_type, operand(rs1), divisor_rval);

  // This result will be used if not dividing by zero
  regular_result =
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_MULT,
                                    result_type, regular_result, zero_div_neg);

  auto *final_result =
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                    result_type, regular_result, zdiv_result);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                               word ? sign_extend_word(final_result)
                                    : to_reg_t(final_result));

  postlude_rel(cpu, jit_block, 4);
}

auto BlockTranslator::translate_mulh(CPU &cpu, uint32_t const rs1,
                                     uint32_t const rs2, uint32_t const rd,
                                     bool const signed_rs1,
                                     bool const signed_rs2) -> void {

  // Create a new block
  auto *jit_block = prelude("mulh");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1, rs2}, rd);
#endif

  // Sign or zero extend both operands to twice the register width. The exact
  // product always fits into it, so it can be computed modulo 2^(2 * XLEN),
  // i.e. unsigned
  auto const &types = parent->types;
  auto *wide_type = types.wide_reg_type;
  auto widen = [&](uint32_t const reg,
                   bool const is_signed) -> gcc_jit_rvalue * {
    auto *value = cond_signed_reg_rval(reg, is_signed);
    if (is_signed) {
      value = gcc_jit_context_new_cast(context, nullptr, value,
                                       types.wide_signed_reg_type);
    }
    return gcc_jit_context_new_cast(context, nullptr, value, wide_type);
  };
  auto *wide_result = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_MULT, wide_type,
      widen(rs1, signed_rs1), widen(rs2, signed_rs2));

  // The high XLEN bits
  auto *shifted_result = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_RSHIFT, wide_type, wide_result,
      gcc_jit_context_new_rvalue_from_int(context, wide_type, machine::xlen));
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                               to_reg_t(shifted_result));

  postlude_rel(cpu, jit_block, 4);
}

auto BlockTranslator::translate_set(CPU &cpu, Cmp const cmp, uint32_t const rs1,
                                    uint32_t const rs2, uint32_t const rd,
                                    reg_t const pc_increment) -> void {
  auto const cmp_op = comparison(cmp);
  auto const is_signed = is_signed_cmp(cmp);

  // Create a new block
  auto *jit_block = prelude("bin_cmp");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1, rs2}, rd);
#endif

  // Calculate result
  auto *rs1_rval = cond_signed_reg_rval(rs1, is_signed);
  auto *rs2_rval = cond_signed_reg_rval(rs2, is_signed);

  auto *jit_result = gcc_jit_context_new_comparison(context, nullptr, cmp_op,
                                                    rs1_rval, rs2_rval);

  jit_result = gcc_jit_context_new_cast(context, nullptr, jit_result,
                                        parent->types.reg_type);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), jit_result);

  postlude_rel(cpu, jit_block, pc_increment);
}

auto BlockTranslator::translate_set_imm(CPU &cpu, Cmp const cmp,
                                        uint32_t const rs1, reg_t const imm,
                                        uint32_t const rd,
                                        reg_t const pc_increment) -> void {
  auto const cmp_op = comparison(cmp);
  auto const is_signed = is_signed_cmp(cmp);

  // Create a new block
  auto *jit_block = prelude("imm_bin_cmp");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1}, rd);
#endif

  // Calculate result
  auto *rs1_rval = cond_signed_reg_rval(rs1, is_signed);
  auto *jit_imm = imm_rval(imm, is_signed);
  auto *jit_result = gcc_jit_context_new_comparison(context, nullptr, cmp_op,
                                                    rs1_rval, jit_imm);

  jit_result = gcc_jit_context_new_cast(context, nullptr, jit_result,
                                        parent->types.reg_type);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), jit_result);

  postlude_rel(cpu, jit_block, pc_increment);
}

// At the same PC, lui & auicpu.pc will always assign the same value to rd
auto BlockTranslator::translate_assign(CPU &cpu, uint32_t const rd,
                                       reg_t const value,
                                       reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude("assign");
#ifdef PRINT_RW
  trace_registers(jit_block, {}, rd);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                               imm_rval(value, false));

  postlude_rel(cpu, jit_block, pc_increment);
}

} // namespace isa
