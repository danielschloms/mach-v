/**
 * @file
 * @author Daniel Schloms
 * @brief Translation of integer loads and stores.
 */

#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <isa/block_translator.hpp>
#include <libgccjit.h>

namespace isa {

auto BlockTranslator::translate_load(CPU &cpu, uint32_t const rd, uint32_t rs1,
                                     reg_t const offset, size_t const n_bytes,
                                     reg_t const pc_increment,
                                     bool const is_signed, bool const direct)
    -> void {

  auto const &types = parent->types;
  auto *const jit_block = prelude("load");
  auto const access =
      begin_memory_access(jit_block, "load", reg_rval(rs1), offset);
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

auto BlockTranslator::translate_store(CPU &cpu, uint32_t const rs2,
                                      uint32_t const rs1, reg_t const offset,
                                      size_t const n_bytes,
                                      reg_t const pc_increment,
                                      bool const direct) -> void {

  auto const &types = parent->types;
  auto *const jit_block = prelude("store");
  auto const access =
      begin_memory_access(jit_block, "store", reg_rval(rs1), offset);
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

} // namespace isa
