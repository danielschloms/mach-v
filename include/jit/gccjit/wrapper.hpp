#pragma once

#ifndef INTERPRETED
#include <cpu/cpu.hpp>
#include <cstdint>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/helpers.hpp>
#include <libgccjit.h>
#include <tuple>
#include <type_traits>
#include <utility>

namespace gccjit {

template <typename T> struct JITType {
  static auto get(gcc_jit_context *ctx) -> gcc_jit_type * {
    using U = std::remove_cv_t<T>;
    if constexpr (std::is_same_v<U, uint8_t>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_UINT8_T);
    } else if constexpr (std::is_same_v<U, uint16_t>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_UINT16_T);
    } else if constexpr (std::is_same_v<U, uint32_t>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_UINT32_T);
    } else if constexpr (std::is_same_v<U, uint64_t>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_UINT64_T);
    } else if constexpr (std::is_same_v<U, int8_t>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_INT8_T);
    } else if constexpr (std::is_same_v<U, int16_t>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_INT16_T);
    } else if constexpr (std::is_same_v<U, int32_t>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_INT32_T);
    } else if constexpr (std::is_same_v<U, int64_t>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_INT64_T);
    } else if constexpr (std::is_same_v<U, CPU *>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_VOID_PTR);
    } else if constexpr (std::is_same_v<U, void>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_VOID);
    } else if constexpr (std::is_pointer_v<U>) {
      return gcc_jit_type_get_pointer(
          JITType<std::remove_pointer_t<U>>::get(ctx));
    } else {
      static_assert(false, "[JIT] Error, unsupported JIT type");
    }
  }
};

template <typename T> struct FunctionTraitsImpl;

// Specialization for function pointers
template <typename R, typename... Args>
struct FunctionTraitsImpl<R (*)(Args...)> {
  using return_type = R;
  using args = std::tuple<Args...>;
  static constexpr std::size_t arity = sizeof...(Args);
};
template <auto F> struct FunctionTraits : FunctionTraitsImpl<decltype(F)> {};

template <typename Tuple, std::size_t... I>
auto make_params_impl(gcc_jit_context *context, std::index_sequence<I...>) {
  return std::array<gcc_jit_param *, sizeof...(I)>{gcc_jit_context_new_param(
      context, nullptr, JITType<std::tuple_element_t<I, Tuple>>::get(context),
      "")...};
}

template <typename Tuple> auto make_params(gcc_jit_context *context) {
  return make_params_impl<Tuple>(
      context, std::make_index_sequence<std::tuple_size_v<Tuple>>{});
}

template <auto F>
auto jit_import(gcc_jit_context *context, char const *name)
    -> gcc_jit_function * {
  using args = typename FunctionTraits<F>::args;
  using return_type = typename FunctionTraits<F>::return_type;
  auto params = make_params<args>(context);
  auto *params_ptr = const_cast<gcc_jit_param **>(params.data());
  return gcc_jit_context_new_function(context, NULL, GCC_JIT_FUNCTION_IMPORTED,
                                      JITType<return_type>::get(context), name,
                                      params.size(), params_ptr, false);
}

template <auto F, typename Signature = decltype(F)> class WrappedInstruction;

// Specialization for function pointers
template <auto F, typename R, typename... Args>
class WrappedInstruction<F, R (*)(CPU *, Args...)> {
private:
  // --- Private variables ---
  const char *name_;
  gcc_jit_function *jit_fun_;
  unsigned const pc_increment_;

  // --- Private functions ---
  template <typename T>
  auto process_arg(gccjit::GCCJIT &jit, T &&arg) -> gcc_jit_rvalue * {
    // Argument conversion
    if constexpr (std::is_integral_v<T> && std::is_signed_v<T>) {
      return jit.imm_rval(std::forward<T>(arg), true);
    } else if constexpr (std::is_integral_v<T> && std::is_unsigned_v<T>) {
      return jit.imm_rval(std::forward<T>(arg), false);
    } else if constexpr (std::is_pointer_v<T>) {
      // For now all pointers are just void*
      return gcc_jit_context_new_rvalue_from_ptr(
          jit.context, jit.parent->types.void_ptr_type, std::forward<T>(arg));
    } else {
      static_assert(false, "Invalid argument type");
    }
    return nullptr;
  }

public:
  // --- Public functions ---
  WrappedInstruction() = delete;
  WrappedInstruction(gcc_jit_context *context, const char *name,
                     unsigned const pc_increment)
      : name_(name), jit_fun_(jit_import<F>(context, name)),
        pc_increment_(pc_increment) {}

  template <typename... CallArgs>
  auto jit_add(gccjit::GCCJIT &jit, CPU *cpu, CallArgs &&...args) {
    static_assert(sizeof...(Args) == sizeof...(CallArgs),
                  "Invalid number of arguments");

    static_assert((std::is_convertible_v<CallArgs &&, Args> && ...),
                  "Incompatible argument types");

    auto *jit_block = prelude(jit, name_);

    std::array<gcc_jit_rvalue *, sizeof...(Args) + 1> jit_args{
        process_arg(jit, cpu),
        process_arg(jit, std::forward<CallArgs>(args))...};

    gcc_jit_block_add_eval(jit_block, NULL,
                           gcc_jit_context_new_call(jit.context, NULL, jit_fun_,
                                                    jit_args.size(),
                                                    jit_args.data()));

    // jit_increment_pc(jit, *cpu, jit_block, pc_increment_);
    postlude_rel(jit, *cpu, jit_block, pc_increment_);
    return jit_args;
  }
};
} // namespace gccjit
#endif