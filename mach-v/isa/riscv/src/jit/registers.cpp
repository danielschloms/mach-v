/**
 * @file
 * @author Daniel Schloms
 * @brief Access of translated code to the guest state: registers, CSRs and the
 * LR/SC reservation.
 */

#include <architecture/guest_registers.hpp>
#include <architecture/riscv.hpp>
#include <bit>
#include <cstdint>
#include <initializer_list>
#include <isa/block_translator.hpp>
#include <libgccjit.h>

namespace isa {

auto BlockTranslator::state_lval(gcc_jit_type *const ptr_type,
                                 void *const address) const
    -> gcc_jit_lvalue * {
  return gcc_jit_rvalue_dereference(
      gcc_jit_context_new_rvalue_from_ptr(context, ptr_type, address), nullptr);
}

auto BlockTranslator::csr_lval(unsigned const csr) const -> gcc_jit_lvalue * {
  auto *const csrs = gcc_jit_context_new_rvalue_from_ptr(
      context, parent->types.reg_ptr_type, guest_state().csrs.data());
  return gcc_jit_context_new_array_access(
      context, nullptr, csrs,
      gcc_jit_context_new_rvalue_from_long(context, parent->types.reg_type,
                                           csr));
}

auto BlockTranslator::reservation_valid_lval() const -> gcc_jit_lvalue * {
  return state_lval(parent->types.bool_ptr_type,
                    &guest_state().reservation_valid);
}

auto BlockTranslator::reservation_address_lval() const -> gcc_jit_lvalue * {
  return state_lval(parent->types.reg_ptr_type,
                    &guest_state().reservation_address);
}

auto BlockTranslator::freg_lval(unsigned const reg) -> gcc_jit_lvalue * {
  return state_cache.local(guest_state().freg_ptr(reg),
                           parent->types.double_type,
                           parent->types.double_ptr_type, true);
}

auto BlockTranslator::freg_rval(unsigned const reg) -> gcc_jit_rvalue * {
  return gcc_jit_lvalue_as_rvalue(
      state_cache.local(guest_state().freg_ptr(reg), parent->types.double_type,
                        parent->types.double_ptr_type, false));
}

auto BlockTranslator::add_call_with_registers(gcc_jit_block *const block,
                                              gcc_jit_rvalue *const call,
                                              GuestRegisters const used,
                                              gcc_jit_lvalue *const result)
    -> void {
  auto const for_each = [](uint32_t registers, auto const &action) -> void {
    for (; registers != 0; registers &= registers - 1) {
      action(static_cast<unsigned>(std::countr_zero(registers)));
    }
  };
  auto const x_memory = [&](unsigned const reg) -> gcc_jit_lvalue * {
    return state_lval(parent->types.reg_ptr_type, guest_state().reg_ptr(reg));
  };
  auto const f_memory = [&](unsigned const reg) -> gcc_jit_lvalue * {
    return state_lval(parent->types.double_ptr_type,
                      guest_state().freg_ptr(reg));
  };
  auto constexpr x0 = uint32_t{1} << zero;

  // The written ones are stored as well, in case the function leaves them
  // unchanged
  for_each((used.x_read | used.x_written) & ~x0,
           [&](unsigned const reg) -> void {
             gcc_jit_block_add_assignment(block, nullptr, x_memory(reg),
                                          reg_rval(reg));
           });
  for_each(used.f_read | used.f_written, [&](unsigned const reg) -> void {
    gcc_jit_block_add_assignment(block, nullptr, f_memory(reg), freg_rval(reg));
  });
  if (result != nullptr) {
    gcc_jit_block_add_assignment(block, nullptr, result, call);
  } else {
    gcc_jit_block_add_eval(block, nullptr, call);
  }
  for_each(used.x_written & ~x0, [&](unsigned const reg) -> void {
    gcc_jit_block_add_assignment(block, nullptr, reg_lval(reg),
                                 gcc_jit_lvalue_as_rvalue(x_memory(reg)));
  });
  for_each(used.f_written, [&](unsigned const reg) -> void {
    gcc_jit_block_add_assignment(block, nullptr, freg_lval(reg),
                                 gcc_jit_lvalue_as_rvalue(f_memory(reg)));
  });
}

#ifdef PRINT_RW
auto BlockTranslator::trace_registers(
    gcc_jit_block *const block, std::initializer_list<reg_t> const sources,
    reg_t const rd) -> void {
  for (auto const reg : sources) {
    if (reg != zero) {
      trace_read(block, abi_name_table.at(reg), reg_rval(reg));
    }
  }
  if (rd != zero) {
    trace_write(abi_name_table.at(rd), reg_rval(rd));
  }
}
#endif

} // namespace isa
