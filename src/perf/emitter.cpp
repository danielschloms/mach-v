/**
 * @file
 * @brief libgccjit emitter for generated performance models.
 */

#ifndef INTERPRETED

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <perf/emitter.hpp>
#include <string>
#include <vector>

namespace perf {

Emitter::Emitter(gccjit::GCCJIT &jit, gcc_jit_block *block)
    : jit_(jit), context_(jit.context), block_(block),
      u64_(jit.parent->types.u64_type),
      u64_ptr_(jit.parent->types.u64_ptr_type) {}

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
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  auto *const pointer = gcc_jit_context_new_rvalue_from_ptr(
      context_, u64_ptr_, const_cast<uint64_t *>(address));
  return gcc_jit_lvalue_as_rvalue(gcc_jit_rvalue_dereference(pointer, nullptr));
}

auto Emitter::store(uint64_t *const address, Rv const value) const -> void {
  auto *const pointer =
      gcc_jit_context_new_rvalue_from_ptr(context_, u64_ptr_, address);
  gcc_jit_block_add_assignment(
      block_, nullptr, gcc_jit_rvalue_dereference(pointer, nullptr), value);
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

auto Emitter::csr(unsigned const csr) const -> Rv {
  return gcc_jit_context_new_cast(context_, nullptr, jit_.csr_rval(csr), u64_);
}

auto Emitter::add(Rv const lhs, Rv const rhs) const -> Rv {
  return gcc_jit_context_new_binary_op(context_, nullptr,
                                       GCC_JIT_BINARY_OP_PLUS, u64_, lhs, rhs);
}

auto Emitter::sat_sub(Rv const value, uint64_t const amount) const -> Rv {
  // max(value, amount) - amount
  return gcc_jit_context_new_binary_op(context_, nullptr,
                                       GCC_JIT_BINARY_OP_MINUS, u64_,
                                       max({value, constant(amount)}),
                                       constant(amount));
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
  auto const name = "perf_" + std::to_string(jit_.perf_n_locals++);
  auto *const lvalue =
      gcc_jit_function_new_local(jit_.function, nullptr, u64_, name.c_str());
  gcc_jit_block_add_assignment(block_, nullptr, lvalue, value);
  return gcc_jit_lvalue_as_rvalue(lvalue);
}

auto Emitter::function(char const *const name, gcc_jit_type *const return_type,
                       std::initializer_list<Rv> const args)
    -> gcc_jit_function * {
  auto &imports = jit_.perf_imports;
  if (auto const it = imports.find(name); it != imports.end()) {
    return it->second;
  }
  auto params = std::vector<gcc_jit_param *>{};
  for (auto *const arg : args) {
    auto const param_name = "p" + std::to_string(params.size());
    params.push_back(gcc_jit_context_new_param(
        context_, nullptr, gcc_jit_rvalue_get_type(arg), param_name.c_str()));
  }
  auto *const function = gcc_jit_context_new_function(
      context_, nullptr, GCC_JIT_FUNCTION_IMPORTED, return_type, name,
      static_cast<int>(params.size()), params.data(), 0);
  imports.emplace(name, function);
  return function;
}

auto Emitter::call(char const *const name, std::initializer_list<Rv> const args)
    -> Rv {
  auto *const callee = function(name, u64_, args);
  auto arg_vector = std::vector<Rv>(args);
  return local(gcc_jit_context_new_call(context_, nullptr, callee,
                                        static_cast<int>(arg_vector.size()),
                                        arg_vector.data()));
}

auto Emitter::call_void(char const *const name,
                        std::initializer_list<Rv> const args) -> void {
  auto *const callee = function(name, jit_.parent->types.void_type, args);
  auto arg_vector = std::vector<Rv>(args);
  gcc_jit_block_add_eval(
      block_, nullptr,
      gcc_jit_context_new_call(context_, nullptr, callee,
                               static_cast<int>(arg_vector.size()),
                               arg_vector.data()));
}

} // namespace perf

#endif
