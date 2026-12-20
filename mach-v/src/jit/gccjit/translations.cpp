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
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <decoder/decoder.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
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
  switch (op_bits) {
  case csr_op_rw:
    translate_csrrw(cpu, src, csr, rd);
    break;
  case csr_op_rs:
    translate_csrrs(cpu, src, csr, rd);
    break;
  case csr_op_rc:
    translate_csrrc(cpu, src, csr, rd);
    break;
  case csr_op_rw | csr_op_imm:
    translate_csrrwi(cpu, src, csr, rd);
    break;
  case csr_op_rs | csr_op_imm:
    translate_csrrsi(cpu, src, csr, rd);
    break;
  default:
    translate_csrrci(cpu, src, csr, rd);
  }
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

auto GCCJIT::translate_load(CPU &cpu, uint32_t const rd, uint32_t rs1,
                            reg_t const offset, size_t const n_bytes,
                            reg_t const pc_increment, bool const is_signed)
    -> void {

  auto const &types = parent->types;
  auto *jit_block = prelude("load");
  auto *slow_block = gcc_jit_function_new_block(function, "load_slow");
  auto *join_block = gcc_jit_function_new_block(function, "load_join");

  // The address is computed up front, as rd may be the same register as rs1
  auto *address = gcc_jit_function_new_local(function, nullptr, types.reg_type,
                                             "load_address");
  gcc_jit_block_add_assignment(
      jit_block, nullptr, address,
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                    types.reg_type, reg_rval(rs1),
                                    imm_rval(offset, false)));
  auto *address_rval = gcc_jit_lvalue_as_rvalue(address);

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
#endif

  // Fast path: plain memory, read directly. address <= read_end - n_bytes
  // (unsigned) is equivalent to address + n_bytes <= read_end without
  // overflow.
  auto const read_end = parent->direct_ranges.read_end;
  if (read_end >= n_bytes) {
    auto *fast_block = gcc_jit_function_new_block(function, "load_fast");
    auto *in_range = gcc_jit_context_new_comparison(
        context, nullptr, GCC_JIT_COMPARISON_LE, address_rval,
        imm_rval(read_end - n_bytes, false));
    gcc_jit_block_end_with_conditional(jit_block, nullptr, in_range, fast_block,
                                       slow_block);

    // Sign or zero extend to register width
    auto *value = gcc_jit_lvalue_as_rvalue(
        direct_mem_lval(address_rval, n_bytes, is_signed));
    if (is_signed) {
      value = gcc_jit_context_new_cast(context, nullptr, value,
                                       types.signed_reg_type);
    }
    gcc_jit_block_add_assignment(fast_block, nullptr, reg_lval(rd),
                                 to_reg_t(value));
    gcc_jit_block_end_with_jump(fast_block, nullptr, join_block);
  } else {
    gcc_jit_block_end_with_jump(jit_block, nullptr, slow_block);
  }

  // Slow path: MMIO or access fault, go through the MMU. It reads into a
  // local, as rd is cached in a local (on a fault, rd keeps its value).
  auto *loaded = gcc_jit_function_new_local(function, nullptr, types.reg_type,
                                            "load_value");
  gcc_jit_block_add_assignment(slow_block, nullptr, loaded, reg_rval(rd));
  auto args = std::to_array({
      address_rval,
      gcc_jit_lvalue_get_address(loaded, nullptr),
      gcc_jit_context_new_rvalue_from_long(context, types.u32_type,
                                           static_cast<long>(n_bytes)),
      gcc_jit_context_new_rvalue_from_int(context, types.bool_type,
                                          static_cast<int>(is_signed)),
  });
  gcc_jit_block_add_eval(slow_block, nullptr,
                         gcc_jit_context_new_call_through_ptr(
                             context, nullptr,
                             parent->functions.mmu_read_to_reg_ptr, args.size(),
                             args.data()));
  gcc_jit_block_add_assignment(slow_block, nullptr, reg_lval(rd),
                               gcc_jit_lvalue_as_rvalue(loaded));
  gcc_jit_block_end_with_jump(slow_block, nullptr, join_block);

  postlude_rel(cpu, jit_block, pc_increment, join_block);

#ifdef PRINT_RW
  print_write(join_block, rd);
  print_dash(join_block);
#endif
}

auto GCCJIT::translate_store(CPU &cpu, uint32_t const rs2, uint32_t const rs1,
                             reg_t const offset, size_t const n_bytes,
                             reg_t const pc_increment) -> void {

  auto const &types = parent->types;
  auto *jit_block = prelude("store");
  auto *slow_block = gcc_jit_function_new_block(function, "store_slow");
  auto *join_block = gcc_jit_function_new_block(function, "store_join");

  auto *address = gcc_jit_function_new_local(function, nullptr, types.reg_type,
                                             "store_address");
  gcc_jit_block_add_assignment(
      jit_block, nullptr, address,
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                    types.reg_type, reg_rval(rs1),
                                    imm_rval(offset, false)));
  auto *address_rval = gcc_jit_lvalue_as_rvalue(address);

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
  print_read_one(jit_block, rs2);
#endif

  // Fast path: plain writable memory, write directly.
  // address - write_begin <= write_size - n_bytes (unsigned) covers both
  // bounds without overflow.
  auto const &ranges = parent->direct_ranges;
  auto const write_size = ranges.write_end - ranges.write_begin;
  if (write_size >= n_bytes) {
    auto *fast_block = gcc_jit_function_new_block(function, "store_fast");
    auto *offset_into_region = gcc_jit_context_new_binary_op(
        context, nullptr, GCC_JIT_BINARY_OP_MINUS, types.reg_type, address_rval,
        imm_rval(ranges.write_begin, false));
    auto *in_range = gcc_jit_context_new_comparison(
        context, nullptr, GCC_JIT_COMPARISON_LE, offset_into_region,
        imm_rval(write_size - n_bytes, false));
    gcc_jit_block_end_with_conditional(jit_block, nullptr, in_range, fast_block,
                                       slow_block);

    // Truncate the register to the store width
    auto *value = gcc_jit_context_new_cast(context, nullptr, reg_rval(rs2),
                                           mem_type(n_bytes, false));
    gcc_jit_block_add_assignment(fast_block, nullptr,
                                 direct_mem_lval(address_rval, n_bytes, false),
                                 value);
    gcc_jit_block_end_with_jump(fast_block, nullptr, join_block);
  } else {
    gcc_jit_block_end_with_jump(jit_block, nullptr, slow_block);
  }

  // Slow path: MMIO or access fault, go through the MMU. It writes from a
  // local, as rs2 is cached in a local.
  auto *stored = gcc_jit_function_new_local(function, nullptr, types.reg_type,
                                            "store_value");
  gcc_jit_block_add_assignment(slow_block, nullptr, stored, reg_rval(rs2));
  auto *rs2_ptr_rval = gcc_jit_context_new_cast(
      context, nullptr, gcc_jit_lvalue_get_address(stored, nullptr),
      types.void_ptr_type);
  auto args = std::to_array({
      address_rval,
      rs2_ptr_rval,
      gcc_jit_context_new_rvalue_from_long(context, types.u32_type,
                                           static_cast<long>(n_bytes)),
  });
  gcc_jit_block_add_eval(slow_block, nullptr,
                         gcc_jit_context_new_call_through_ptr(
                             context, nullptr, parent->functions.mmu_write_ptr,
                             args.size(), args.data()));
  gcc_jit_block_end_with_jump(slow_block, nullptr, join_block);

  postlude_rel(cpu, jit_block, pc_increment, join_block);

#ifdef PRINT_RW
  print_dash(join_block);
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
  print_dash(jit_block);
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
  print_dash(jit_block);
#endif
}

auto GCCJIT::translate_csrrw(CPU &cpu, uint32_t const rs1, reg_t const csr,
                             uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude("csrrw");

  // Save CSR value
  auto *tmp = gcc_jit_function_new_local(function, nullptr,
                                         parent->types.reg_type, "tmp_csrrw");
  gcc_jit_block_add_assignment(jit_block, nullptr, tmp, csr_rval(csr));

  // Move rs1 value into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr),
                               reg_rval(rs1));

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
#endif

  // Move saved temporary into rd
  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                                 gcc_jit_lvalue_as_rvalue(tmp));
  }

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  print_write(jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrs(CPU &cpu, uint32_t const rs1, reg_t const csr,
                             uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude("csrrs");

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR, parent->types.reg_type,
      csr_rval(csr), reg_rval(rs1));

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), csr_rval(csr));

  // Move masking result into CSR
  if (rs1 != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr),
                                 result_rval);
  }

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  print_write(jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrc(CPU &cpu, uint32_t const rs1, reg_t const csr,
                             uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude("csrrc");

  // Compute masking result
  // Note: high bits in rs1 are to be cleared in the CSR, i.e. C[csr] &= ~X[rs1]
  auto *result_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, parent->types.reg_type,
      csr_rval(csr),
      gcc_jit_context_new_unary_op(context, nullptr,
                                   GCC_JIT_UNARY_OP_BITWISE_NEGATE,
                                   parent->types.reg_type, reg_rval(rs1)));

#ifdef PRINT_RW
  print_read_one(jit_block, rs1);
#endif

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), csr_rval(csr));

  // Move masking result into CSR
  if (rs1 != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr),
                                 result_rval);
  }

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  print_write(jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrwi(CPU &cpu, reg_t const imm, reg_t const csr,
                              uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude("csrrwi");

  // Move CSR value into rd
  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd),
                                 csr_rval(csr));
  }

  // Move imm into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr),
                               imm_rval(imm, false));

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  print_write(jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrsi(CPU &cpu, reg_t const imm, reg_t const csr,
                              uint32_t const rd) -> void {

  // Create a new block
  auto *jit_block = prelude("csrrsi");

  // Compute masking result
  auto *result_rval = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR, parent->types.reg_type,
      csr_rval(csr), imm_rval(imm, false));

  // Move old CSR value into rd
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), csr_rval(csr));

  // Move move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr), result_rval);

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  print_write(jit_block, rd);
#endif
}

auto GCCJIT::translate_csrrci(CPU &cpu, reg_t const imm, reg_t const csr,
                              uint32_t const rd) -> void {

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
  gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), csr_rval(csr));

  // Move move masking result into CSR
  gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr), result_rval);

  postlude_rel(cpu, jit_block, 4);

#ifdef PRINT_RW
  print_write(jit_block, rd);
#endif
}
} // namespace gccjit