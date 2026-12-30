/**
 * @file
 * @author Daniel Schloms
 * @brief The parts of loads and stores that do not depend on the instruction:
 * the choice between direct access and slow path, and the end of the latter.
 */

#include <cstddef>
#include <isa/traits.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <string>

namespace gccjit {

// Not const with PRINT_RW
// NOLINTNEXTLINE(readability-make-member-function-const)
auto GCCJIT::begin_memory_access(gcc_jit_block *const block,
                                 std::string const &name,
                                 gcc_jit_rvalue *const base,
                                 isa::addr_t const offset) -> MemoryAccess {
#ifdef PRINT_RW
  traces_memory_ = true;
#endif
  auto *const slow =
      gcc_jit_function_new_block(function, (name + "_slow").c_str());
  auto *const join =
      gcc_jit_function_new_block(function, (name + "_join").c_str());

  // The address is computed up front, as the instruction may write the register
  // of the base
  auto *const address = gcc_jit_function_new_local(
      function, nullptr, parent->types.reg_type, (name + "_address").c_str());
  gcc_jit_block_add_assignment(
      block, nullptr, address,
      gcc_jit_context_new_binary_op(context, nullptr, GCC_JIT_BINARY_OP_PLUS,
                                    parent->types.reg_type, base,
                                    imm_rval(offset, false)));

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
#ifdef PRINT_RW
  trace_memory(fast, access.address, n_bytes, false);
#endif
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

auto GCCJIT::leave_in_slow_path(MemoryAccess const &access,
                                isa::addr_t const pc, bool const direct)
    -> bool {
  // The interpreter would run the code of the hook again
  if (!direct || instrumented_) {
    return false;
  }
  gcc_jit_block_end_with_jump(access.slow, nullptr, get_leave_exit(pc));
  return true;
}

auto GCCJIT::end_slow_path(MemoryAccess const &access, isa::addr_t const pc,
                           gcc_jit_rvalue *const success) -> gcc_jit_block * {
  auto *const done = gcc_jit_function_new_block(function, "slow_done");
  gcc_jit_block_end_with_conditional(access.slow, nullptr, success, done,
                                     get_leave_exit(pc));
  return done;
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

} // namespace gccjit
