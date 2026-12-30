/**
 * @file
 * @author Daniel Schloms
 * @brief libgccjit emitter for generated performance models.
 */

#ifndef INTERPRETED

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <isa/block_translator.hpp>
#include <isa/traits.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <perf/emitter.hpp>
#include <vector>
#ifdef MACHV_PERF_TRACE
#include <perf_model.hpp>
#endif

namespace perf {

namespace {

// GCCJIT::InstructionHook: context is the instruction's EmitFn
auto emit_instruction(void *const context, gccjit::GCCJIT &jit, CPU &cpu,
                      gcc_jit_block *const block, isa::Insn const insn,
                      isa::addr_t const pc) -> gcc_jit_block * {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  auto const emit = reinterpret_cast<EmitFn>(context);
  // arm_jit() armed it, for a BlockTranslator
  auto emitter = Emitter(static_cast<isa::BlockTranslator &>(jit), block);
  emit(emitter, cpu, insn, pc);
#ifdef MACHV_PERF_TRACE
  emitter.call_void(&trace_instruction, {emitter.constant(pc)},
                    {.begin = &state, .size = sizeof(State)});
#endif
  return emitter.block();
}

} // namespace

auto arm_jit(isa::BlockTranslator &jit, EmitFn const emit, isa::Insn const insn,
             isa::addr_t const pc) -> void {
  jit.arm_instruction_hook(
      &emit_instruction,
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      reinterpret_cast<void *>(emit), insn, pc);
}

Emitter::Emitter(isa::BlockTranslator &jit, gcc_jit_block *block)
    : jit_(jit), context_(jit.context), block_(block),
      u64_(jit.parent->types.u64_type), void_(jit.parent->types.void_type) {}

auto Emitter::constant(uint64_t const value) const -> Rv {
  // Same bit pattern, values >= 2^63 are wrapped back by the cast
  return gcc_jit_context_new_cast(
      context_, nullptr,
      gcc_jit_context_new_rvalue_from_long(
          context_, jit_.parent->types.i64_type, static_cast<long>(value)),
      u64_);
}

auto Emitter::ptr(void const *const pointer) const -> Rv {
  // The pointer is only passed on, never written through by JIT code
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  return gcc_jit_context_new_rvalue_from_ptr(
      context_, jit_.parent->types.void_ptr_type, const_cast<void *>(pointer));
}

auto Emitter::load(uint64_t const *const address) const -> Rv {
  // The address is only used as a key and for the load on entry
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  auto *const key = const_cast<uint64_t *>(address);
  return gcc_jit_lvalue_as_rvalue(jit_.state_cache.value(key));
}

auto Emitter::store(uint64_t *const address, Rv const value) const -> void {
  gcc_jit_block_add_assignment(block_, nullptr, jit_.state_cache.value(address),
                               value);
}

auto Emitter::emit_call(Rv const call, bool const has_result,
                        Touches const touches) -> Rv {
  if (touches.size == 0) {
    if (has_result) {
      return local(call);
    }
    eval(call);
    return nullptr;
  }
  // block_ -> write back -> call -> reload -> continue
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  auto const begin = reinterpret_cast<uintptr_t>(touches.begin);
  auto const end = begin + touches.size;
  auto &cache = jit_.state_cache;
  auto *const call_block = gcc_jit_function_new_block(jit_.function, "call");
  gcc_jit_block_end_with_jump(block_, nullptr,
                              cache.store_block(call_block, begin, end));
  block_ = call_block;
  Rv result = nullptr;
  if (has_result) {
    result = local(call);
  } else {
    eval(call);
  }
  auto *const next = gcc_jit_function_new_block(jit_.function, "after_call");
  gcc_jit_block_end_with_jump(call_block, nullptr,
                              cache.load_block(next, begin, end));
  block_ = next;
  return result;
}

auto Emitter::push(uint64_t *const buffer, size_t const n, Rv const value) const
    -> void {
  // Same as TimingBuffer<n>::push. Each assignment is a statement, so the
  // loads are evaluated in order.
  for (size_t i = n - 1; i > 0; --i) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    store(buffer + i, load(buffer + i - 1));
  }
  store(buffer, value);
}

auto Emitter::reg(unsigned const reg) const -> Rv {
  return gcc_jit_context_new_cast(context_, nullptr, jit_.reg_rval(reg), u64_);
}

auto Emitter::sync_registers(CPU &cpu) -> void {
  auto const &registers = cpu.state.registers;
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  auto const begin = reinterpret_cast<uintptr_t>(registers.data());
  auto *const next = gcc_jit_function_new_block(jit_.function, "synced");
  gcc_jit_block_end_with_jump(
      block_, nullptr,
      jit_.state_cache.store_block(next, begin, begin + sizeof(registers)));
  block_ = next;
}

auto Emitter::csr(unsigned const csr) const -> Rv {
  return gcc_jit_context_new_cast(context_, nullptr, jit_.csr_rval(csr), u64_);
}

auto Emitter::add(Rv const lhs, Rv const rhs) const -> Rv {
  return gcc_jit_context_new_binary_op(context_, nullptr,
                                       GCC_JIT_BINARY_OP_PLUS, u64_, lhs, rhs);
}

auto Emitter::sat_sub(Rv const value, uint64_t const amount) const -> Rv {
  // max(value, amount) - amount
  return gcc_jit_context_new_binary_op(
      context_, nullptr, GCC_JIT_BINARY_OP_MINUS, u64_,
      max({value, constant(amount)}), constant(amount));
}

auto Emitter::max(std::initializer_list<Rv> const values) const -> Rv {
  Rv result = nullptr;
  for (auto *const value : values) {
    if (result == nullptr) {
      result = value;
      continue;
    }
    // max(a, b) = b ^ ((a ^ b) & -(a > b)), which GCC turns into a cmov
    auto *const greater = gcc_jit_context_new_cast(
        context_, nullptr,
        gcc_jit_context_new_comparison(context_, nullptr, GCC_JIT_COMPARISON_GT,
                                       result, value),
        u64_);
    auto *const mask = gcc_jit_context_new_unary_op(
        context_, nullptr, GCC_JIT_UNARY_OP_MINUS, u64_, greater);
    auto *const diff = gcc_jit_context_new_binary_op(
        context_, nullptr, GCC_JIT_BINARY_OP_BITWISE_XOR, u64_, result, value);
    auto *const masked = gcc_jit_context_new_binary_op(
        context_, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, u64_, diff, mask);
    result = gcc_jit_context_new_binary_op(
        context_, nullptr, GCC_JIT_BINARY_OP_BITWISE_XOR, u64_, value, masked);
  }
  return result != nullptr ? result : constant(0);
}

auto Emitter::local(Rv const value) -> Rv {
  // A temporary: unique without a name
  auto *const lvalue = gcc_jit_function_new_temp(jit_.function, nullptr, u64_);
  gcc_jit_block_add_assignment(block_, nullptr, lvalue, value);
  return gcc_jit_lvalue_as_rvalue(lvalue);
}

auto Emitter::call_through(void *const fn, gcc_jit_type *const return_type,
                           std::initializer_list<Rv> const args) const -> Rv {
  auto arg_vector = std::vector<Rv>(args);
  auto param_types = std::vector<gcc_jit_type *>{};
  param_types.reserve(arg_vector.size());
  for (auto *const arg : arg_vector) {
    param_types.push_back(gcc_jit_rvalue_get_type(arg));
  }
  auto *const fn_type = gcc_jit_context_new_function_ptr_type(
      context_, nullptr, return_type, static_cast<int>(param_types.size()),
      param_types.data(), 0);
  return gcc_jit_context_new_call_through_ptr(
      context_, nullptr,
      gcc_jit_context_new_rvalue_from_ptr(context_, fn_type, fn),
      static_cast<int>(arg_vector.size()), arg_vector.data());
}

auto Emitter::eval(Rv const value) const -> void {
  gcc_jit_block_add_eval(block_, nullptr, value);
}

} // namespace perf

#endif
