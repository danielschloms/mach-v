#pragma once

#include "jit/jit.hpp"
#include "jit/jit_helpers.hpp"
#include <cstdint>
#include <libgccjit.h>
#include <tuple>
#include <type_traits>
#include <utility>

template <typename T> struct JITType {
  static gcc_jit_type *get(gcc_jit_context *ctx) {
    using U = std::remove_cv_t<T>;
    if constexpr (std::is_same_v<U, uint8_t>)
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_UINT8_T);
    else if constexpr (std::is_same_v<U, uint16_t>)
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_UINT16_T);
    else if constexpr (std::is_same_v<U, uint32_t>)
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_UINT32_T);
    else if constexpr (std::is_same_v<U, uint64_t>)
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_UINT64_T);
    else if constexpr (std::is_same_v<U, int8_t>)
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_INT8_T);
    else if constexpr (std::is_same_v<U, int16_t>)
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_INT16_T);
    else if constexpr (std::is_same_v<U, int32_t>)
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_INT32_T);
    else if constexpr (std::is_same_v<U, int64_t>)
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_INT64_T);
    else if constexpr (std::is_pointer_v<U>)
      return gcc_jit_type_get_pointer(
          JITType<std::remove_pointer_t<U>>::get(ctx));
    else
      static_assert(false, "[JIT] Error, unsupported JIT type");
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

template <typename... Args>
auto make_params(gcc_jit_context *context)
    -> std::array<gcc_jit_param *, sizeof...(Args)> {
  return std::array<gcc_jit_param *, sizeof...(Args)>{gcc_jit_context_new_param(
      context, nullptr, JITType<Args>::get(context), "")...};
}

template <auto F>
auto wrap_jit(gcc_jit_context *context, char const *name)
    -> gcc_jit_function * {
  using args = typename FunctionTraits<F>::args;
  using return_type = typename FunctionTraits<F>::return_type;
  auto const params = make_params<args>(context);
  return gcc_jit_context_new_function(context, NULL, GCC_JIT_FUNCTION_IMPORTED,
                                      JITType<return_type>::get(context), name,
                                      params.size(), params.data(), false);
}

template <auto F, typename Signature = decltype(F)> class WrappedFunction;

// Specialization for function pointers
template <auto F, typename R, typename... Args>
class WrappedFunction<F, R (*)(Args...)> {
private:
  // --- Private variables ---
  const char *name_;
  gcc_jit_function *jit_fun_;

  // --- Private functions ---
  template <typename T> gcc_jit_rvalue *process_arg(JIT &jit, T &&arg) {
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
    std::unreachable();
    return nullptr;
  }

public:
  // --- Public functions ---
  WrappedFunction() = delete;
  WrappedFunction(gcc_jit_context *context, const char *name)
      : name_(name), jit_fun_(wrap_jit<F>(context, name)) {}

  template <typename... CallArgs> auto jit_add(JIT &jit, CallArgs &&...args) {
    static_assert(sizeof...(Args) == sizeof...(CallArgs),
                  "Invalid number of arguments");

    static_assert((std::is_convertible_v<CallArgs &&, Args> && ...),
                  "Incompatible argument types");

    std::array<gcc_jit_rvalue *, sizeof...(Args)> jit_args{
        process_arg(jit, std::forward<CallArgs>(args))...};

    // TODO: add JIT function
    return jit_args;
  }
};