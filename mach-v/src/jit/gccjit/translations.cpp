/**
 * @file
 * @author Daniel Schloms
 * @brief Translation of loads and stores, atomic instructions, floating-point
 * moves and sign operations, and CSR instructions.
 */

#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <utility>

namespace gccjit {

// --- Public function definitions ---

auto GCCJIT::translate_csr(CPU &cpu, reg_t const op_bits, reg_t const src,
                           reg_t const csr, uint32_t const rd) -> void {
  auto const &types = parent->types;
  auto const is_imm = (op_bits & csr_op_imm) != 0;
  auto const kind = op_bits & ~csr_op_imm;

  // Create a new block
  auto *jit_block = prelude("csr");
#ifdef PRINT_RW
  trace_registers(jit_block, {is_imm ? zero : src}, rd);
#endif

  // An rvalue is evaluated by the statement that uses it, and rd may be the
  // same register as src: save the old CSR value, write the CSR (which reads
  // src), and assign rd last.
  auto *old_value =
      gcc_jit_function_new_local(function, nullptr, types.reg_type, "csr_old");
  gcc_jit_block_add_assignment(jit_block, nullptr, old_value, csr_rval(csr));
  auto *old_rval = gcc_jit_lvalue_as_rvalue(old_value);

  // Set and clear do not write the CSR if src is x0 or 0
  if (kind == csr_op_rw || src != 0) {
    auto *new_rval = is_imm ? imm_rval(src, false) : reg_rval(src);
    if (kind == csr_op_rs) {
      new_rval = gcc_jit_context_new_binary_op(
          context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR, types.reg_type,
          old_rval, new_rval);
    } else if (kind == csr_op_rc) {
      new_rval = gcc_jit_context_new_binary_op(
          context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, types.reg_type,
          old_rval,
          gcc_jit_context_new_unary_op(context, nullptr,
                                       GCC_JIT_UNARY_OP_BITWISE_NEGATE,
                                       types.reg_type, new_rval));
    }
    gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr), new_rval);
  }

  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), old_rval);
  }

  postlude_rel(cpu, jit_block, 4);
}

auto GCCJIT::translate_load(CPU &cpu, uint32_t const rd, uint32_t rs1,
                            reg_t const offset, size_t const n_bytes,
                            reg_t const pc_increment, bool const is_signed,
                            bool const direct) -> void {

  auto const &types = parent->types;
  auto const access = begin_memory_access("load", rs1, offset);
#ifdef PRINT_RW
  trace_registers(access.block, {rs1}, rd);
#endif

  // Fast path: plain memory, read directly (into x0: nothing to do)
  if (auto *const fast_block = direct_read_block(access, n_bytes);
      fast_block != nullptr) {
    if (rd != zero) {
      // Sign or zero extend to register width
      auto *value = gcc_jit_lvalue_as_rvalue(
          direct_mem_lval(access.address, n_bytes, is_signed));
      if (is_signed) {
        value = gcc_jit_context_new_cast(context, nullptr, value,
                                         types.signed_reg_type);
      }
      gcc_jit_block_add_assignment(fast_block, nullptr, reg_lval(rd),
                                   to_reg_t(value));
    }
    gcc_jit_block_end_with_jump(fast_block, nullptr, access.join);
  }

  if (!leave_in_slow_path(access, cpu.pc, direct)) {
    // Slow path: MMIO or access fault, go through the MMU. It reads into a
    // local, as rd is cached in a local. Also for x0, as reading a device can
    // have side effects.
    auto *loaded = gcc_jit_function_new_local(function, nullptr, types.reg_type,
                                              "load_value");
    auto args = std::to_array({
        access.address,
        gcc_jit_lvalue_get_address(loaded, nullptr),
        gcc_jit_context_new_rvalue_from_long(context, types.u32_type,
                                             static_cast<long>(n_bytes)),
        gcc_jit_context_new_rvalue_from_int(context, types.bool_type,
                                            static_cast<int>(is_signed)),
    });
    auto *const done = end_slow_path(access, cpu.pc,
                                     gcc_jit_context_new_call_through_ptr(
                                         context, nullptr,
                                         parent->functions.mmu_read_to_reg_ptr,
                                         args.size(), args.data()));
    if (rd != zero) {
      gcc_jit_block_add_assignment(done, nullptr, reg_lval(rd),
                                   gcc_jit_lvalue_as_rvalue(loaded));
    }
    gcc_jit_block_end_with_jump(done, nullptr, access.join);
  }

  postlude_rel(cpu, access.block, pc_increment, access.join);
}

auto GCCJIT::translate_store(CPU &cpu, uint32_t const rs2, uint32_t const rs1,
                             reg_t const offset, size_t const n_bytes,
                             reg_t const pc_increment, bool const direct)
    -> void {

  auto const &types = parent->types;
  auto const access = begin_memory_access("store", rs1, offset);
#ifdef PRINT_RW
  trace_registers(access.block, {rs1, rs2}, zero);
#endif

  // Fast path: plain writable memory, write directly
  if (auto *const fast_block = direct_write_block(access, n_bytes);
      fast_block != nullptr) {
    // Truncate the register to the store width
    auto *value = gcc_jit_context_new_cast(context, nullptr, reg_rval(rs2),
                                           mem_type(n_bytes, false));
    gcc_jit_block_add_assignment(
        fast_block, nullptr, direct_mem_lval(access.address, n_bytes, false),
        value);
#ifdef PRINT_RW
    trace_memory(fast_block, access.address, n_bytes, true);
#endif
    gcc_jit_block_end_with_jump(fast_block, nullptr, access.join);
  }

  if (!leave_in_slow_path(access, cpu.pc, direct)) {
    // Slow path: MMIO or access fault, go through the MMU. It writes from a
    // local, as rs2 is cached in a local.
    auto *stored = gcc_jit_function_new_local(function, nullptr, types.reg_type,
                                              "store_value");
    gcc_jit_block_add_assignment(access.slow, nullptr, stored, reg_rval(rs2));
    auto *rs2_ptr_rval = gcc_jit_context_new_cast(
        context, nullptr, gcc_jit_lvalue_get_address(stored, nullptr),
        types.void_ptr_type);
    auto args = std::to_array({
        access.address,
        rs2_ptr_rval,
        gcc_jit_context_new_rvalue_from_long(context, types.u32_type,
                                             static_cast<long>(n_bytes)),
    });
    auto *const done =
        end_slow_path(access, cpu.pc,
                      gcc_jit_context_new_call_through_ptr(
                          context, nullptr, parent->functions.mmu_write_ptr,
                          args.size(), args.data()));
    gcc_jit_block_end_with_jump(done, nullptr, access.join);
  }

  postlude_rel(cpu, access.block, pc_increment, access.join);
}

auto GCCJIT::assign_sign_extended(gcc_jit_block *const block, uint32_t const rd,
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

auto GCCJIT::amo_result(gcc_jit_block *&block, AmoOp const op,
                        size_t const n_bytes, gcc_jit_rvalue *const old,
                        gcc_jit_rvalue *const src) const -> gcc_jit_rvalue * {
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

auto GCCJIT::translate_amo(CPU &cpu, AmoOp const op, uint32_t const rd,
                           uint32_t const rs1, uint32_t const rs2,
                           size_t const n_bytes, reg_t const pc_increment)
    -> bool {
  if (instrumented_) {
    return false;
  }
  auto const access = begin_memory_access("amo", rs1, 0);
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

auto GCCJIT::translate_lr(CPU &cpu, uint32_t const rd, uint32_t const rs1,
                          size_t const n_bytes, reg_t const pc_increment)
    -> bool {
  if (instrumented_) {
    return false;
  }
  auto const access = begin_memory_access("lr", rs1, 0);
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

auto GCCJIT::translate_sc(CPU &cpu, uint32_t const rd, uint32_t const rs1,
                          uint32_t const rs2, size_t const n_bytes,
                          reg_t const pc_increment) -> bool {
  if (instrumented_) {
    return false;
  }
  auto const access = begin_memory_access("sc", rs1, 0);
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

auto GCCJIT::freg_lval(unsigned const reg) -> gcc_jit_lvalue * {
  return state_cache.local(cpu_->state.freg_ptr(reg), parent->types.double_type,
                           parent->types.double_ptr_type, true);
}

auto GCCJIT::freg_rval(unsigned const reg) -> gcc_jit_rvalue * {
  return gcc_jit_lvalue_as_rvalue(
      state_cache.local(cpu_->state.freg_ptr(reg), parent->types.double_type,
                        parent->types.double_ptr_type, false));
}

auto GCCJIT::freg_contents(unsigned const reg) -> gcc_jit_rvalue * {
  return gcc_jit_context_new_bitcast(context, nullptr, freg_rval(reg),
                                     mem_type(sizeof(freg_t), false));
}

auto GCCJIT::write_freg(gcc_jit_block *const block, unsigned const reg,
                        gcc_jit_rvalue *const contents) -> void {
  gcc_jit_block_add_assignment(
      block, nullptr, freg_lval(reg),
      gcc_jit_context_new_bitcast(context, nullptr, contents,
                                  parent->types.double_type));
}

auto GCCJIT::freg_value(unsigned const reg, size_t const n_bytes)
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

auto GCCJIT::to_freg(gcc_jit_rvalue *value, size_t const n_bytes) const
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

auto GCCJIT::call_fp_access(MemoryAccess const &access, reg_t const pc,
                            FpAccess const slow_path, uint32_t const freg,
                            bool const is_load) -> void {
  auto const &types = parent->types;
  auto params =
      std::to_array({types.void_ptr_type, types.reg_type, types.reg_type});
  auto *const type = gcc_jit_context_new_function_ptr_type(
      context, nullptr, types.bool_type, params.size(), params.data(), 0);
  auto *const function_ptr = gcc_jit_context_new_rvalue_from_ptr(
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      context, type, reinterpret_cast<void *>(slow_path));
  auto args = std::to_array(
      {gcc_jit_context_new_rvalue_from_ptr(context, types.void_ptr_type, cpu_),
       imm_rval(freg, false), access.address});
  // The function accesses the register in memory
  auto *const memory = gcc_jit_rvalue_dereference(
      gcc_jit_context_new_rvalue_from_ptr(context, types.double_ptr_type,
                                          cpu_->state.freg_ptr(freg)),
      nullptr);
  gcc_jit_block_add_assignment(access.slow, nullptr, memory, freg_rval(freg));
  auto *const done = end_slow_path(
      access, pc,
      gcc_jit_context_new_call_through_ptr(context, nullptr, function_ptr,
                                           args.size(), args.data()));
  if (is_load) {
    gcc_jit_block_add_assignment(done, nullptr, freg_lval(freg),
                                 gcc_jit_lvalue_as_rvalue(memory));
  }
  gcc_jit_block_end_with_jump(done, nullptr, access.join);
}

auto GCCJIT::translate_fp_load(CPU &cpu, uint32_t const rd, uint32_t const rs1,
                               reg_t const offset, size_t const n_bytes,
                               reg_t const pc_increment,
                               FpAccess const slow_path, bool const direct)
    -> void {
  auto const access = begin_memory_access("fp_load", rs1, offset);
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
    call_fp_access(access, cpu.pc, slow_path, rd, true);
  }
  postlude_rel(cpu, access.block, pc_increment, access.join);
}

auto GCCJIT::translate_fp_store(CPU &cpu, uint32_t const rs2,
                                uint32_t const rs1, reg_t const offset,
                                size_t const n_bytes, reg_t const pc_increment,
                                FpAccess const slow_path, bool const direct)
    -> void {
  auto const access = begin_memory_access("fp_store", rs1, offset);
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
    call_fp_access(access, cpu.pc, slow_path, rs2, false);
  }
  postlude_rel(cpu, access.block, pc_increment, access.join);
}

auto GCCJIT::translate_move_x_to_f(CPU &cpu, uint32_t const rd,
                                   uint32_t const rs1, size_t const n_bytes,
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

auto GCCJIT::translate_move_f_to_x(CPU &cpu, uint32_t const rd,
                                   uint32_t const rs1, size_t const n_bytes,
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

auto GCCJIT::translate_fp_sign(CPU &cpu, SignOp const op, uint32_t const rd,
                               uint32_t const rs1, uint32_t const rs2,
                               size_t const n_bytes, reg_t const pc_increment)
    -> void {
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

} // namespace gccjit
