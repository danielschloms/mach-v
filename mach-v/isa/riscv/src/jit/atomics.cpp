/**
 * @file
 * @author Daniel Schloms
 * @brief Translation of atomic instructions (A extension).
 */

#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <isa/block_translator.hpp>
#include <libgccjit.h>
#include <utility>

namespace isa {

auto BlockTranslator::assign_sign_extended(gcc_jit_block *const block,
                                           uint32_t const rd,
                                           gcc_jit_rvalue *const value,
                                           size_t const n_bytes) -> void {
  if (rd == zero) {
    return;
  }
  auto *const signed_value = gcc_jit_context_new_cast(context, nullptr, value,
                                                      mem_type(n_bytes, true));
  gcc_jit_block_add_assignment(
      block, nullptr, reg_lval(rd),
      to_reg_t(gcc_jit_context_new_cast(context, nullptr, signed_value,
                                        parent->types.signed_reg_type)));
}

auto BlockTranslator::amo_result(gcc_jit_block *&block, AmoOp const op,
                                 size_t const n_bytes,
                                 gcc_jit_rvalue *const old,
                                 gcc_jit_rvalue *const src) const
    -> gcc_jit_rvalue * {
  auto const binary =
      [&](gcc_jit_binary_op const binary_op) -> gcc_jit_rvalue * {
    return gcc_jit_context_new_binary_op(context, nullptr, binary_op,
                                         mem_type(n_bytes, false), old, src);
  };
  // libgccjit has no conditional expression: branch (GCC turns it into a
  // conditional move)
  auto const select = [&](gcc_jit_comparison const comparison,
                          bool const is_signed) -> gcc_jit_rvalue * {
    auto *const type = mem_type(n_bytes, is_signed);
    auto *const take_old = gcc_jit_function_new_block(function, "amo_old");
    auto *const next = gcc_jit_function_new_block(function, "amo_next");
    auto *const result =
        gcc_jit_function_new_temp(function, nullptr, mem_type(n_bytes, false));
    gcc_jit_block_add_assignment(block, nullptr, result, src);
    gcc_jit_block_end_with_conditional(
        block, nullptr,
        gcc_jit_context_new_comparison(
            context, nullptr, comparison,
            gcc_jit_context_new_cast(context, nullptr, old, type),
            gcc_jit_context_new_cast(context, nullptr, src, type)),
        take_old, next);
    gcc_jit_block_add_assignment(take_old, nullptr, result, old);
    gcc_jit_block_end_with_jump(take_old, nullptr, next);
    block = next;
    return gcc_jit_lvalue_as_rvalue(result);
  };

  switch (op) {
  case AmoOp::swap:
    return src;
  case AmoOp::add:
    return binary(GCC_JIT_BINARY_OP_PLUS);
  case AmoOp::xor_:
    return binary(GCC_JIT_BINARY_OP_BITWISE_XOR);
  case AmoOp::and_:
    return binary(GCC_JIT_BINARY_OP_BITWISE_AND);
  case AmoOp::or_:
    return binary(GCC_JIT_BINARY_OP_BITWISE_OR);
  case AmoOp::min:
    return select(GCC_JIT_COMPARISON_LT, true);
  case AmoOp::max:
    return select(GCC_JIT_COMPARISON_GT, true);
  case AmoOp::minu:
    return select(GCC_JIT_COMPARISON_LT, false);
  case AmoOp::maxu:
    return select(GCC_JIT_COMPARISON_GT, false);
  default:
    std::unreachable();
  }
}

auto BlockTranslator::translate_amo(CPU &cpu, AmoOp const op, uint32_t const rd,
                                    uint32_t const rs1, uint32_t const rs2,
                                    size_t const n_bytes,
                                    reg_t const pc_increment) -> bool {
  if (is_instrumented()) {
    return false;
  }
  auto *const jit_block = prelude("amo");
  auto const access = begin_memory_access(jit_block, "amo", reg_rval(rs1), 0);
#ifdef PRINT_RW
  trace_registers(access.block, {rs1, rs2}, rd);
#endif

  // All writable plain memory can be read as well
  if (auto *fast_block =
          direct_write_block(check_alignment(access, n_bytes), n_bytes);
      fast_block != nullptr) {
    // Both operands in locals, as rd may be the same register as rs2
    auto *const type = mem_type(n_bytes, false);
    auto *const old = gcc_jit_function_new_temp(function, nullptr, type);
    auto *const src = gcc_jit_function_new_temp(function, nullptr, type);
    auto *const memory = direct_mem_lval(access.address, n_bytes, false);
#ifdef PRINT_RW
    trace_memory(fast_block, access.address, n_bytes, false);
#endif
    gcc_jit_block_add_assignment(fast_block, nullptr, old,
                                 gcc_jit_lvalue_as_rvalue(memory));
    gcc_jit_block_add_assignment(
        fast_block, nullptr, src,
        gcc_jit_context_new_cast(context, nullptr, reg_rval(rs2), type));
    auto *const result =
        amo_result(fast_block, op, n_bytes, gcc_jit_lvalue_as_rvalue(old),
                   gcc_jit_lvalue_as_rvalue(src));
    gcc_jit_block_add_assignment(fast_block, nullptr, memory, result);
#ifdef PRINT_RW
    trace_memory(fast_block, access.address, n_bytes, true);
#endif
    assign_sign_extended(fast_block, rd, gcc_jit_lvalue_as_rvalue(old),
                         n_bytes);
    gcc_jit_block_end_with_jump(fast_block, nullptr, access.join);
  }

  leave_in_slow_path(access, cpu.pc, true);
  postlude_rel(cpu, access.block, pc_increment, access.join);

  return true;
}

auto BlockTranslator::translate_lr(CPU &cpu, uint32_t const rd,
                                   uint32_t const rs1, size_t const n_bytes,
                                   reg_t const pc_increment) -> bool {
  if (is_instrumented()) {
    return false;
  }
  auto *const jit_block = prelude("lr");
  auto const access = begin_memory_access(jit_block, "lr", reg_rval(rs1), 0);
#ifdef PRINT_RW
  trace_registers(access.block, {rs1}, rd);
#endif

  if (auto *const fast_block =
          direct_read_block(check_alignment(access, n_bytes), n_bytes);
      fast_block != nullptr) {
    gcc_jit_block_add_assignment(fast_block, nullptr,
                                 parent->reservation_valid_lval,
                                 gcc_jit_context_new_rvalue_from_int(
                                     context, parent->types.bool_type, 1));
    gcc_jit_block_add_assignment(
        fast_block, nullptr, parent->reservation_address_lval, access.address);
    assign_sign_extended(fast_block, rd,
                         gcc_jit_lvalue_as_rvalue(
                             direct_mem_lval(access.address, n_bytes, false)),
                         n_bytes);
    gcc_jit_block_end_with_jump(fast_block, nullptr, access.join);
  }

  leave_in_slow_path(access, cpu.pc, true);
  postlude_rel(cpu, access.block, pc_increment, access.join);

  return true;
}

auto BlockTranslator::translate_sc(CPU &cpu, uint32_t const rd,
                                   uint32_t const rs1, uint32_t const rs2,
                                   size_t const n_bytes,
                                   reg_t const pc_increment) -> bool {
  if (is_instrumented()) {
    return false;
  }
  auto *const jit_block = prelude("sc");
  auto const access = begin_memory_access(jit_block, "sc", reg_rval(rs1), 0);
#ifdef PRINT_RW
  trace_registers(access.block, {rs1, rs2}, rd);
#endif

  // Ends the reservation and the instruction. Not in the slow path: the
  // interpreter repeats the instruction, and needs the reservation.
  auto const finish = [&](gcc_jit_block *const block,
                          reg_t const result) -> void {
    gcc_jit_block_add_assignment(block, nullptr, parent->reservation_valid_lval,
                                 gcc_jit_context_new_rvalue_from_int(
                                     context, parent->types.bool_type, 0));
    if (rd != zero) {
      gcc_jit_block_add_assignment(block, nullptr, reg_lval(rd),
                                   imm_rval(result, false));
    }
    gcc_jit_block_end_with_jump(block, nullptr, access.join);
  };

  auto reserved_access = check_alignment(access, n_bytes);
  auto *const reserved = gcc_jit_function_new_block(function, "sc_reserved");
  auto *const failed = gcc_jit_function_new_block(function, "sc_failed");
  gcc_jit_block_end_with_conditional(
      reserved_access.block, nullptr,
      gcc_jit_context_new_binary_op(
          context, nullptr, GCC_JIT_BINARY_OP_LOGICAL_AND,
          parent->types.bool_type,
          gcc_jit_lvalue_as_rvalue(parent->reservation_valid_lval),
          gcc_jit_context_new_comparison(
              context, nullptr, GCC_JIT_COMPARISON_EQ,
              gcc_jit_lvalue_as_rvalue(parent->reservation_address_lval),
              access.address)),
      reserved, failed);
  finish(failed, 1);

  reserved_access.block = reserved;
  if (auto *const fast_block = direct_write_block(reserved_access, n_bytes);
      fast_block != nullptr) {
    gcc_jit_block_add_assignment(
        fast_block, nullptr, direct_mem_lval(access.address, n_bytes, false),
        gcc_jit_context_new_cast(context, nullptr, reg_rval(rs2),
                                 mem_type(n_bytes, false)));
#ifdef PRINT_RW
    trace_memory(fast_block, access.address, n_bytes, true);
#endif
    finish(fast_block, 0);
  }

  leave_in_slow_path(access, cpu.pc, true);
  postlude_rel(cpu, access.block, pc_increment, access.join);

  return true;
}

} // namespace isa
