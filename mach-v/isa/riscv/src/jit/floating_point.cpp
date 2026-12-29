/**
 * @file
 * @author Daniel Schloms
 * @brief Translation of floating-point loads, stores, moves and sign operations
 * (F and D extensions). The other instructions are calls
 * (translate_call(), translate_value_call()).
 */

#include <architecture/float.hpp>
#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <isa/block_translator.hpp>
#include <libgccjit.h>

namespace isa {

auto BlockTranslator::freg_contents(unsigned const reg) -> gcc_jit_rvalue * {
  return gcc_jit_context_new_bitcast(context, nullptr, freg_rval(reg),
                                     mem_type(sizeof(freg_t), false));
}

auto BlockTranslator::write_freg(gcc_jit_block *const block, unsigned const reg,
                                 gcc_jit_rvalue *const contents) -> void {
  gcc_jit_block_add_assignment(
      block, nullptr, freg_lval(reg),
      gcc_jit_context_new_bitcast(context, nullptr, contents,
                                  parent->types.double_type));
}

auto BlockTranslator::freg_value(unsigned const reg, size_t const n_bytes)
    -> gcc_jit_rvalue * {
  auto *const contents = freg_contents(reg);
#if MACHV_FLEN == 64
  if (n_bytes < sizeof(freg_t)) {
    auto *const type = mem_type(n_bytes, false);
    auto *const freg_type = mem_type(sizeof(freg_t), false);
    auto const binary = [&](gcc_jit_binary_op const op, gcc_jit_rvalue *lhs,
                            gcc_jit_rvalue *rhs) -> gcc_jit_rvalue * {
      return gcc_jit_context_new_binary_op(context, nullptr, op, type, lhs,
                                           rhs);
    };
    auto *const nan = gcc_jit_context_new_rvalue_from_long(
        context, type, static_cast<long>(f32_canonical_nan));
    auto *const is_boxed = gcc_jit_context_new_comparison(
        context, nullptr, GCC_JIT_COMPARISON_GE, contents,
        gcc_jit_context_new_rvalue_from_long(context, freg_type,
                                             static_cast<long>(f32_box)));
    // libgccjit has no conditional expression: nan ^ ((value ^ nan) & mask),
    // where the mask is all ones if the value is NaN-boxed, and 0 otherwise
    auto *const mask = gcc_jit_context_new_unary_op(
        context, nullptr, GCC_JIT_UNARY_OP_MINUS, type,
        gcc_jit_context_new_cast(context, nullptr, is_boxed, type));
    auto *const value =
        gcc_jit_context_new_cast(context, nullptr, contents, type);
    return binary(GCC_JIT_BINARY_OP_BITWISE_XOR, nan,
                  binary(GCC_JIT_BINARY_OP_BITWISE_AND,
                         binary(GCC_JIT_BINARY_OP_BITWISE_XOR, value, nan),
                         mask));
  }
#endif
  return contents;
}

auto BlockTranslator::to_freg(gcc_jit_rvalue *value, size_t const n_bytes) const
    -> gcc_jit_rvalue * {
  auto *const freg_type = mem_type(sizeof(freg_t), false);
  value = gcc_jit_context_new_cast(context, nullptr, value, freg_type);
#if MACHV_FLEN == 64
  if (n_bytes < sizeof(freg_t)) {
    value = gcc_jit_context_new_binary_op(
        context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR, freg_type, value,
        gcc_jit_context_new_rvalue_from_long(context, freg_type,
                                             static_cast<long>(f32_box)));
  }
#endif
  return value;
}

auto BlockTranslator::call_fp_access(CPU &cpu, MemoryAccess const &access,
                                     FpAccess const slow_path,
                                     uint32_t const freg, bool const is_load)
    -> void {
  auto const &types = parent->types;
  auto params =
      std::to_array({types.void_ptr_type, types.reg_type, types.reg_type});
  auto *const type = gcc_jit_context_new_function_ptr_type(
      context, nullptr, types.bool_type, params.size(), params.data(), 0);
  auto *const function_ptr = gcc_jit_context_new_rvalue_from_ptr(
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      context, type, reinterpret_cast<void *>(slow_path));
  auto args = std::to_array(
      {gcc_jit_context_new_rvalue_from_ptr(context, types.void_ptr_type, &cpu),
       imm_rval(freg, false), access.address});
  // The function accesses the register in memory
  auto *const memory = gcc_jit_rvalue_dereference(
      gcc_jit_context_new_rvalue_from_ptr(context, types.double_ptr_type,
                                          cpu.state.freg_ptr(freg)),
      nullptr);
  gcc_jit_block_add_assignment(access.slow, nullptr, memory, freg_rval(freg));
  auto *const done = end_slow_path(
      access, cpu.pc,
      gcc_jit_context_new_call_through_ptr(context, nullptr, function_ptr,
                                           args.size(), args.data()));
  if (is_load) {
    gcc_jit_block_add_assignment(done, nullptr, freg_lval(freg),
                                 gcc_jit_lvalue_as_rvalue(memory));
  }
  gcc_jit_block_end_with_jump(done, nullptr, access.join);
}

auto BlockTranslator::translate_fp_load(CPU &cpu, uint32_t const rd,
                                        uint32_t const rs1, reg_t const offset,
                                        size_t const n_bytes,
                                        reg_t const pc_increment,
                                        FpAccess const slow_path,
                                        bool const direct) -> void {
  auto *const jit_block = prelude("fp_load");
  auto const access =
      begin_memory_access(jit_block, "fp_load", reg_rval(rs1), offset);
#ifdef PRINT_RW
  trace_registers(access.block, {rs1}, zero);
#endif
  if (auto *const fast_block = direct_read_block(access, n_bytes);
      fast_block != nullptr) {
    auto *const value = gcc_jit_lvalue_as_rvalue(
        direct_mem_lval(access.address, n_bytes, false));
    write_freg(fast_block, rd, to_freg(value, n_bytes));
    gcc_jit_block_end_with_jump(fast_block, nullptr, access.join);
  }
  if (!leave_in_slow_path(access, cpu.pc, direct)) {
    call_fp_access(cpu, access, slow_path, rd, true);
  }
  postlude_rel(cpu, access.block, pc_increment, access.join);
}

auto BlockTranslator::translate_fp_store(CPU &cpu, uint32_t const rs2,
                                         uint32_t const rs1, reg_t const offset,
                                         size_t const n_bytes,
                                         reg_t const pc_increment,
                                         FpAccess const slow_path,
                                         bool const direct) -> void {
  auto *const jit_block = prelude("fp_store");
  auto const access =
      begin_memory_access(jit_block, "fp_store", reg_rval(rs1), offset);
#ifdef PRINT_RW
  trace_registers(access.block, {rs1}, zero);
#endif
  if (auto *const fast_block = direct_write_block(access, n_bytes);
      fast_block != nullptr) {
    auto *const value = gcc_jit_context_new_cast(
        context, nullptr, freg_contents(rs2), mem_type(n_bytes, false));
    gcc_jit_block_add_assignment(
        fast_block, nullptr, direct_mem_lval(access.address, n_bytes, false),
        value);
#ifdef PRINT_RW
    trace_memory(fast_block, access.address, n_bytes, true);
#endif
    gcc_jit_block_end_with_jump(fast_block, nullptr, access.join);
  }
  if (!leave_in_slow_path(access, cpu.pc, direct)) {
    call_fp_access(cpu, access, slow_path, rs2, false);
  }
  postlude_rel(cpu, access.block, pc_increment, access.join);
}

auto BlockTranslator::translate_move_x_to_f(CPU &cpu, uint32_t const rd,
                                            uint32_t const rs1,
                                            size_t const n_bytes,
                                            reg_t const pc_increment) -> void {
  auto *const jit_block = prelude("move_x_to_f");
#ifdef PRINT_RW
  trace_registers(jit_block, {rs1}, zero);
#endif

  auto *const value = gcc_jit_context_new_cast(context, nullptr, reg_rval(rs1),
                                               mem_type(n_bytes, false));
  write_freg(jit_block, rd, to_freg(value, n_bytes));

  postlude_rel(cpu, jit_block, pc_increment);
}

auto BlockTranslator::translate_move_f_to_x(CPU &cpu, uint32_t const rd,
                                            uint32_t const rs1,
                                            size_t const n_bytes,
                                            reg_t const pc_increment) -> void {
  auto *const jit_block = prelude("move_f_to_x");
#ifdef PRINT_RW
  trace_registers(jit_block, {}, rd);
#endif

  auto *const value = gcc_jit_context_new_cast(
      context, nullptr, freg_contents(rs1), mem_type(n_bytes, true));
  gcc_jit_block_add_assignment(
      jit_block, nullptr, reg_lval(rd),
      to_reg_t(gcc_jit_context_new_cast(context, nullptr, value,
                                        parent->types.signed_reg_type)));

  postlude_rel(cpu, jit_block, pc_increment);
}

auto BlockTranslator::translate_fp_sign(CPU &cpu, SignOp const op,
                                        uint32_t const rd, uint32_t const rs1,
                                        uint32_t const rs2,
                                        size_t const n_bytes,
                                        reg_t const pc_increment) -> void {
  auto *const jit_block = prelude("fp_sign");
  auto *const type = mem_type(n_bytes, false);
  auto const binary = [&](gcc_jit_binary_op const bit_op, gcc_jit_rvalue *lhs,
                          gcc_jit_rvalue *rhs) -> gcc_jit_rvalue * {
    return gcc_jit_context_new_binary_op(context, nullptr, bit_op, type, lhs,
                                         rhs);
  };

  auto const sign_bit = uint64_t{1} << ((n_bytes * 8) - 1);
  auto *const sign_mask = gcc_jit_context_new_rvalue_from_long(
      context, type, static_cast<long>(sign_bit));
  auto *const magnitude_mask = gcc_jit_context_new_rvalue_from_long(
      context, type, static_cast<long>(sign_bit - 1));

  auto *result = freg_value(rs1, n_bytes);
  auto *sign = freg_value(rs2, n_bytes);
  // xor_ changes the sign of the first operand, the others replace it
  if (op != SignOp::xor_) {
    result = binary(GCC_JIT_BINARY_OP_BITWISE_AND, result, magnitude_mask);
  }
  if (op == SignOp::negate) {
    sign = binary(GCC_JIT_BINARY_OP_BITWISE_XOR, sign, sign_mask);
  }
  result = binary(GCC_JIT_BINARY_OP_BITWISE_XOR, result,
                  binary(GCC_JIT_BINARY_OP_BITWISE_AND, sign, sign_mask));
  write_freg(jit_block, rd, to_freg(result, n_bytes));

  postlude_rel(cpu, jit_block, pc_increment);
}

} // namespace isa
