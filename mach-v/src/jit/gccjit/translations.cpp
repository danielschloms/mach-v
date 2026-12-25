/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements relevant JIT translation functions for the RISC-V
 * "I" base instruction set, as well as the "M" extension.
 */

#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <cpu/trap.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <decoder/decoder.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <string>
#include <utility>

namespace gccjit {

#ifdef VERBOSE
#define CPRINTF(...) std::printf(__VA_ARGS__)
#else
#define CPRINTF(...)
#endif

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

constexpr auto comparison(Cmp const cmp) -> gcc_jit_comparison {
  switch (cmp) {
  case Cmp::eq:
    return GCC_JIT_COMPARISON_EQ;
  case Cmp::ne:
    return GCC_JIT_COMPARISON_NE;
  case Cmp::lt:
  case Cmp::ltu:
    return GCC_JIT_COMPARISON_LT;
  case Cmp::ge:
  case Cmp::geu:
    return GCC_JIT_COMPARISON_GE;
  default:
    std::unreachable();
  }
}

} // namespace

// --- Public function definitions ---

auto GCCJIT::translate_op(CPU &cpu, Op const op, uint32_t const rs1,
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

auto GCCJIT::translate_csr(CPU &cpu, reg_t const op_bits, reg_t const src,
                           reg_t const csr, uint32_t const rd) -> void {
  auto const &types = parent->types;
  auto const is_imm = (op_bits & csr_op_imm) != 0;
  auto const kind = op_bits & ~csr_op_imm;

  // Create a new block
  auto *jit_block = prelude("csr");

  // An rvalue is evaluated by the statement that uses it, and rd may be the
  // same register as src: save the old CSR value, write the CSR (which reads
  // src), and assign rd last.
  auto *old_value =
      gcc_jit_function_new_local(function, nullptr, types.reg_type, "csr_old");
  gcc_jit_block_add_assignment(jit_block, nullptr, old_value, csr_rval(csr));
  auto *old_rval = gcc_jit_lvalue_as_rvalue(old_value);

#ifdef PRINT_RW
  if (!is_imm) {
    print_read_one(jit_block, src);
  }
#endif

  // Set and clear do not write the CSR if src is x0 or 0, and writes to
  // read-only CSRs are ignored (as shape::zicsr())
  if (!is_read_only_csr(csr) && (kind == csr_op_rw || src != 0)) {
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

#ifdef PRINT_RW
  print_write(jit_block, rd);
#endif
}

auto GCCJIT::translate_nop(CPU &cpu, reg_t const pc_increment) -> void {
  // This exists solely as a jump target
  // Create a new block
  auto *jit_block = prelude("nop");

  postlude_rel(cpu, jit_block, pc_increment);
#ifdef PRINT_RW
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_binary(CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                              uint32_t const rd, Op const operation,
                              reg_t const pc_increment) -> void {
  auto const op = binary_op(operation);
  auto const arith_shift = operation == Op::sra;

  // Create a new block
  auto *jit_block = prelude("bin");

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

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
  print_read_one(jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), jit_result);

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_op_imm(CPU &cpu, Op const operation, uint32_t const rs1,
                              reg_t const imm, uint32_t const rd,
                              reg_t const pc_increment) -> void {
  if (is_word(operation)) {
    translate_word(cpu, operation, rs1, zero, imm, true, rd, pc_increment);
    return;
  }
  auto const op = binary_op(operation);
  auto const arith_shift = operation == Op::sra;

  // Create a new block
  auto *jit_block = prelude("imm_bin");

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

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), jit_result);

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_set(CPU &cpu, Cmp const cmp, uint32_t const rs1,
                           uint32_t const rs2, uint32_t const rd,
                           reg_t const pc_increment) -> void {
  auto const cmp_op = comparison(cmp);
  auto const is_signed = is_signed_cmp(cmp);

  // Create a new block
  auto *jit_block = prelude("bin_cmp");

  // Calculate result
  auto *rs1_rval = cond_signed_reg_rval(rs1, is_signed);
  auto *rs2_rval = cond_signed_reg_rval(rs2, is_signed);

  auto *jit_result = gcc_jit_context_new_comparison(context, nullptr, cmp_op,
                                                    rs1_rval, rs2_rval);

  jit_result = gcc_jit_context_new_cast(context, nullptr, jit_result,
                                        parent->types.reg_type);

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
  print_read_one(jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), jit_result);

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_set_imm(CPU &cpu, Cmp const cmp, uint32_t const rs1,
                               reg_t const imm, uint32_t const rd,
                               reg_t const pc_increment) -> void {
  auto const cmp_op = comparison(cmp);
  auto const is_signed = is_signed_cmp(cmp);

  // Create a new block
  auto *jit_block = prelude("imm_bin_cmp");

  // Calculate result
  auto *rs1_rval = cond_signed_reg_rval(rs1, is_signed);
  auto *jit_imm = imm_rval(imm, is_signed);
  auto *jit_result = gcc_jit_context_new_comparison(context, nullptr, cmp_op,
                                                    rs1_rval, jit_imm);

  jit_result = gcc_jit_context_new_cast(context, nullptr, jit_result,
                                        parent->types.reg_type);

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), jit_result);

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

// At the same PC, lui & auicpu.pc will always assign the same value to rd
auto GCCJIT::translate_assign(CPU &cpu, uint32_t const rd, reg_t const value,
                              reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude("assign");

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                               imm_rval(value, false));

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

auto GCCJIT::begin_memory_access(std::string const &name, uint32_t const rs1,
                                 reg_t const offset) -> MemoryAccess {
  auto *const block = prelude(name.c_str());
  auto *const slow =
      gcc_jit_function_new_block(function, (name + "_slow").c_str());
  auto *const join =
      gcc_jit_function_new_block(function, (name + "_join").c_str());

  // The address is computed up front, as rd may be the same register as rs1
  auto *const address = gcc_jit_function_new_local(
      function, nullptr, parent->types.reg_type, (name + "_address").c_str());
  gcc_jit_block_add_assignment(
      block, nullptr, address,
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                    parent->types.reg_type, reg_rval(rs1),
                                    imm_rval(offset, false)));

#ifdef PRINT_RW
  print_read_one(block, rs1);
#endif

  return {.block = block,
          .slow = slow,
          .join = join,
          .address = gcc_jit_lvalue_as_rvalue(address)};
}

auto GCCJIT::direct_read_block(MemoryAccess const &access,
                               size_t const n_bytes) const -> gcc_jit_block * {
  auto const read_end = parent->direct_ranges.read_end;
  if (read_end < n_bytes) {
    gcc_jit_block_end_with_jump(access.block, nullptr, access.slow);
    return nullptr;
  }
  // address <= read_end - n_bytes (unsigned) is equivalent to
  // address + n_bytes <= read_end without overflow
  auto *const fast = gcc_jit_function_new_block(function, "load_fast");
  auto *const in_range = gcc_jit_context_new_comparison(
      context, nullptr, GCC_JIT_COMPARISON_LE, access.address,
      imm_rval(read_end - n_bytes, false));
  gcc_jit_block_end_with_conditional(access.block, nullptr, in_range, fast,
                                     access.slow);
  return fast;
}

auto GCCJIT::direct_write_block(MemoryAccess const &access,
                                size_t const n_bytes) const -> gcc_jit_block * {
  auto const &ranges = parent->direct_ranges;
  auto const write_size = ranges.write_end - ranges.write_begin;
  if (write_size < n_bytes) {
    gcc_jit_block_end_with_jump(access.block, nullptr, access.slow);
    return nullptr;
  }
  // address - write_begin <= write_size - n_bytes (unsigned) covers both
  // bounds without overflow
  auto *const fast = gcc_jit_function_new_block(function, "store_fast");
  auto *const region_offset = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_MINUS, parent->types.reg_type,
      access.address, imm_rval(ranges.write_begin, false));
  auto *const in_range = gcc_jit_context_new_comparison(
      context, nullptr, GCC_JIT_COMPARISON_LE, region_offset,
      imm_rval(write_size - n_bytes, false));
  gcc_jit_block_end_with_conditional(access.block, nullptr, in_range, fast,
                                     access.slow);
  return fast;
}

auto GCCJIT::leave_in_slow_path(MemoryAccess const &access, reg_t const pc,
                                bool const direct) -> bool {
  // The interpreter would run the code of the hook again
  if (!direct || instrumented_) {
    return false;
  }
  gcc_jit_block_end_with_jump(access.slow, nullptr, get_leave_exit(pc));
  return true;
}

auto GCCJIT::end_slow_path(MemoryAccess const &access, reg_t const pc,
                           gcc_jit_rvalue *const success) -> gcc_jit_block * {
  auto *const done = gcc_jit_function_new_block(function, "slow_done");
  gcc_jit_block_end_with_conditional(access.slow, nullptr, success, done,
                                     get_leave_exit(pc));
  return done;
}

auto GCCJIT::translate_load(CPU &cpu, uint32_t const rd, uint32_t rs1,
                            reg_t const offset, size_t const n_bytes,
                            reg_t const pc_increment, bool const is_signed,
                            bool const direct) -> void {

  auto const &types = parent->types;
  auto const access = begin_memory_access("load", rs1, offset);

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

#ifdef PRINT_RW
  print_write(access.join, rd);
  print_dash(access.join);
#endif
}

auto GCCJIT::translate_store(CPU &cpu, uint32_t const rs2, uint32_t const rs1,
                             reg_t const offset, size_t const n_bytes,
                             reg_t const pc_increment, bool const direct)
    -> void {

  auto const &types = parent->types;
  auto const access = begin_memory_access("store", rs1, offset);

#ifdef PRINT_RW
  print_read_one(access.block, rs2);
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

#ifdef PRINT_RW
  print_dash(access.join);
#endif
}

auto GCCJIT::check_alignment(MemoryAccess const &access,
                             size_t const n_bytes) const -> MemoryAccess {
  auto *const aligned = gcc_jit_function_new_block(function, "aligned");
  gcc_jit_block_end_with_conditional(
      access.block, nullptr,
      gcc_jit_context_new_comparison(
          context, nullptr, GCC_JIT_COMPARISON_EQ,
          gcc_jit_context_new_binary_op(context, nullptr,
                                        GCC_JIT_BINARY_OP_BITWISE_AND,
                                        parent->types.reg_type, access.address,
                                        imm_rval(n_bytes - 1, false)),
          imm_rval(0, false)),
      aligned, access.slow);
  return {.block = aligned,
          .slow = access.slow,
          .join = access.join,
          .address = access.address};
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
  print_read_one(access.block, rs2);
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
    gcc_jit_block_add_assignment(fast_block, nullptr, old,
                                 gcc_jit_lvalue_as_rvalue(memory));
    gcc_jit_block_add_assignment(
        fast_block, nullptr, src,
        gcc_jit_context_new_cast(context, nullptr, reg_rval(rs2), type));
    auto *const result =
        amo_result(fast_block, op, n_bytes, gcc_jit_lvalue_as_rvalue(old),
                   gcc_jit_lvalue_as_rvalue(src));
    gcc_jit_block_add_assignment(fast_block, nullptr, memory, result);
    assign_sign_extended(fast_block, rd, gcc_jit_lvalue_as_rvalue(old),
                         n_bytes);
    gcc_jit_block_end_with_jump(fast_block, nullptr, access.join);
  }

  leave_in_slow_path(access, cpu.pc, true);
  postlude_rel(cpu, access.block, pc_increment, access.join);

#ifdef PRINT_RW
  print_write(access.join, rd);
  print_dash(access.join);
#endif
  return true;
}

auto GCCJIT::translate_lr(CPU &cpu, uint32_t const rd, uint32_t const rs1,
                          size_t const n_bytes, reg_t const pc_increment)
    -> bool {
  if (instrumented_) {
    return false;
  }
  auto const access = begin_memory_access("lr", rs1, 0);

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

#ifdef PRINT_RW
  print_write(access.join, rd);
  print_dash(access.join);
#endif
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
  print_read_one(access.block, rs2);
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
    finish(fast_block, 0);
  }

  leave_in_slow_path(access, cpu.pc, true);
  postlude_rel(cpu, access.block, pc_increment, access.join);

#ifdef PRINT_RW
  print_write(access.join, rd);
  print_dash(access.join);
#endif
  return true;
}

auto GCCJIT::freg_lval(unsigned const reg) -> gcc_jit_lvalue * {
  return state_cache.local(cpu_->freg_ptr(reg), parent->types.double_type,
                           parent->types.double_ptr_type, true);
}

auto GCCJIT::freg_rval(unsigned const reg) -> gcc_jit_rvalue * {
  return gcc_jit_lvalue_as_rvalue(
      state_cache.local(cpu_->freg_ptr(reg), parent->types.double_type,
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
                                          cpu_->freg_ptr(freg)),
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

#ifdef PRINT_RW
  print_dash(access.join);
#endif
}

auto GCCJIT::translate_fp_store(CPU &cpu, uint32_t const rs2,
                                uint32_t const rs1, reg_t const offset,
                                size_t const n_bytes, reg_t const pc_increment,
                                FpAccess const slow_path, bool const direct)
    -> void {
  auto const access = begin_memory_access("fp_store", rs1, offset);
  if (auto *const fast_block = direct_write_block(access, n_bytes);
      fast_block != nullptr) {
    auto *const value = gcc_jit_context_new_cast(
        context, nullptr, freg_contents(rs2), mem_type(n_bytes, false));
    gcc_jit_block_add_assignment(
        fast_block, nullptr, direct_mem_lval(access.address, n_bytes, false),
        value);
    gcc_jit_block_end_with_jump(fast_block, nullptr, access.join);
  }
  if (!leave_in_slow_path(access, cpu.pc, direct)) {
    call_fp_access(access, cpu.pc, slow_path, rs2, false);
  }
  postlude_rel(cpu, access.block, pc_increment, access.join);

#ifdef PRINT_RW
  print_dash(access.join);
#endif
}

auto GCCJIT::translate_move_x_to_f(CPU &cpu, uint32_t const rd,
                                   uint32_t const rs1, size_t const n_bytes,
                                   reg_t const pc_increment) -> void {
  auto *const jit_block = prelude("move_x_to_f");

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
#endif

  auto *const value = gcc_jit_context_new_cast(context, nullptr, reg_rval(rs1),
                                               mem_type(n_bytes, false));
  write_freg(jit_block, rd, to_freg(value, n_bytes));

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_move_f_to_x(CPU &cpu, uint32_t const rd,
                                   uint32_t const rs1, size_t const n_bytes,
                                   reg_t const pc_increment) -> void {
  auto *const jit_block = prelude("move_f_to_x");

  auto *const value = gcc_jit_context_new_cast(
      context, nullptr, freg_contents(rs1), mem_type(n_bytes, true));
  gcc_jit_block_add_assignment(
      jit_block, nullptr, reg_lval(rd),
      to_reg_t(gcc_jit_context_new_cast(context, nullptr, value,
                                        parent->types.signed_reg_type)));

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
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

#ifdef PRINT_RW
  print_dash(jit_block);
#endif
}

// Doing the branch operation itself can also be JIT compiled
auto GCCJIT::translate_branch(CPU &cpu, Cmp const cmp, uint32_t const rs1,
                              uint32_t const rs2, reg_t const taken_offset,
                              reg_t const not_taken_offset,
                              bool const recorded_taken) -> void {
  auto const cmp_op = comparison(cmp);
  auto const signed_op = is_signed_cmp(cmp);
  auto *jit_block = prelude("branch");

  // The condition is kept in a local: finalize() ends the block with a
  // conditional jump on it (end_branch())
  auto *taken = gcc_jit_function_new_local(
      function, nullptr, parent->types.bool_type, "branch_taken");
  gcc_jit_block_add_assignment(
      jit_block, nullptr, taken,
      gcc_jit_context_new_comparison(context, nullptr, cmp_op,
                                     cond_signed_reg_rval(rs1, signed_op),
                                     cond_signed_reg_rval(rs2, signed_op)));

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
  print_read_one(jit_block, rs2);
#endif

  // The recorded direction is the likely one: GCC lays out the trace as the
  // fall-through path
  auto *const long_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_LONG);
  auto expect_args = std::to_array({
      gcc_jit_context_new_cast(context, nullptr,
                               gcc_jit_lvalue_as_rvalue(taken), long_type),
      gcc_jit_context_new_rvalue_from_long(context, long_type,
                                           recorded_taken ? 1 : 0),
  });
  auto *const likely_taken = gcc_jit_context_new_comparison(
      context, nullptr, GCC_JIT_COMPARISON_NE,
      gcc_jit_context_new_call(context, nullptr, builtin_expect,
                               expect_args.size(), expect_args.data()),
      gcc_jit_context_zero(context, long_type));

  postlude_branch(cpu, jit_block, likely_taken, cpu.pc + taken_offset,
                  cpu.pc + not_taken_offset);

#ifdef PRINT_RW
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_jal(CPU &cpu, uint32_t const rd, reg_t const simm,
                           reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude("jal");

  if (rd != zero) {
    // JAL, otherwise just J
    auto const link_pc = cpu.pc + pc_increment;
    gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                                 imm_rval(link_pc, false));
  }

  postlude_rel(cpu, jit_block, simm);

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_jalr(CPU &cpu, uint32_t const rd, uint32_t const rs1,
                            reg_t const simm, reg_t const pc_increment)
    -> void {

  // Create a new block
  auto *jit_block = prelude("jalr");

  // (rs1 + simm) & ~1
  auto *target_pc_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, parent->types.reg_type,
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                    parent->types.reg_type, reg_rval(rs1),
                                    imm_rval(simm, false)),
      imm_rval(~reg_t{1}, false));

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
#endif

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

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_word(CPU &cpu, Op const op, uint32_t const rs1,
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

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
  if (!use_imm) {
    print_read_one(jit_block, rs2);
  }
#endif

  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                               sign_extend_word(result));

  postlude_rel(cpu, jit_block, pc_increment);

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_div(CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                           uint32_t const rd, gcc_jit_binary_op const op,
                           bool const is_signed, bool const word) -> void {

  auto const &types = parent->types;

  // Create a new block
  auto *jit_block = prelude(word ? "divw" : "div");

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

  // Calculate result
  gcc_jit_rvalue *zdiv_result = nullptr;
  switch (op) {
  case GCC_JIT_BINARY_OP_DIVIDE:
    zdiv_result = constant(-1);
    break;
  case GCC_JIT_BINARY_OP_MODULO:
    zdiv_result = operand(rs1);
    break;
  default:
    zdiv_result = constant(0);
    CPRINTF("[JIT - Division] Warning, this function is meant for division "
            "and remainder, zero division result set to 0\n");
    break;
  }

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

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
  print_read_one(jit_block, rs2);
#endif

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                               word ? sign_extend_word(final_result)
                                    : to_reg_t(final_result));

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_mulh(CPU &cpu, uint32_t const rs1, uint32_t const rs2,
                            uint32_t const rd, bool const signed_rs1,
                            bool const signed_rs2) -> void {

  // Create a new block
  auto *jit_block = prelude("mulh");

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
  print_read_one(jit_block, rs2);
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

#ifdef PRINT_RW
  print_write(jit_block, rd);
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_trap(CPU &cpu, reg_t const cause, reg_t const tval)
    -> void {
  auto const &types = parent->types;
  auto *jit_block = prelude("trap");

  // take_trap() reads the PC of the instruction, and sets the one to go to
  gcc_jit_block_add_assignment(jit_block, nullptr, parent->pc_lval,
                               imm_rval(cpu.pc, false));

  auto params =
      std::to_array({types.void_ptr_type, types.reg_type, types.reg_type});
  auto *const type = gcc_jit_context_new_function_ptr_type(
      context, nullptr, types.void_type, params.size(), params.data(), 0);
  auto *const function_ptr = gcc_jit_context_new_rvalue_from_ptr(
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      context, type, reinterpret_cast<void *>(take_trap));
  auto args = std::to_array(
      {gcc_jit_context_new_rvalue_from_ptr(context, types.void_ptr_type, &cpu),
       imm_rval(cause, false), imm_rval(tval, false)});
  gcc_jit_block_add_eval(
      jit_block, nullptr,
      gcc_jit_context_new_call_through_ptr(context, nullptr, function_ptr,
                                           args.size(), args.data()));

  postlude_abs(cpu, jit_block);
#ifdef PRINT_RW
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_mret(CPU &cpu) -> void {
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
#ifdef PRINT_RW
  print_dash(jit_block);
#endif
}

} // namespace gccjit
