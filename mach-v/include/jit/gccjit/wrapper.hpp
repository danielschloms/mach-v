/**
 * @file
 * @author Daniel Schloms
 * @brief Generic JIT wrapper for simple instructions, which are translated as
 * a call to their (extern "C") implementation.
 */

#pragma once

#ifndef INTERPRETED
#include <array>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <libgccjit.h>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

namespace gccjit {

template <typename T> struct JITType {
  static auto get(gcc_jit_context *ctx) -> gcc_jit_type * {
    using U = std::remove_cv_t<T>;
    if constexpr (std::is_same_v<U, bool>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_BOOL);
    } else if constexpr (std::is_same_v<U, uint8_t>) {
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
    } else if constexpr (std::is_same_v<U, void>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_VOID);
    } else if constexpr (std::is_pointer_v<U>) {
      // All pointers are passed as void *
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_VOID_PTR);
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
auto make_params_impl(gcc_jit_context *context,
                      [[maybe_unused]] std::index_sequence<I...> seq) {
  // libgccjit copies the names, so temporaries are fine
  return std::array<gcc_jit_param *, sizeof...(I)>{gcc_jit_context_new_param(
      context, nullptr, JITType<std::tuple_element_t<I, Tuple>>::get(context),
      ("p" + std::to_string(I)).c_str())...};
}

template <typename Tuple> auto make_params(gcc_jit_context *context) {
  return make_params_impl<Tuple>(
      context, std::make_index_sequence<std::tuple_size_v<Tuple>>{});
}

/**
 * @brief Import the (extern "C") function F as @a name into @a context.
 */
template <auto F>
auto jit_import(gcc_jit_context *context, char const *name)
    -> gcc_jit_function * {
  using args = typename FunctionTraits<F>::args;
  using return_type = typename FunctionTraits<F>::return_type;
  auto params = make_params<args>(context);
  return gcc_jit_context_new_function(context, nullptr,
                                      GCC_JIT_FUNCTION_IMPORTED,
                                      JITType<return_type>::get(context), name,
                                      params.size(), params.data(), 0);
}

template <auto F, typename Signature = decltype(F)> struct PointerCall;

/**
 * @brief Translates an instruction into a call of F through a constant function
 * pointer, i.e. without importing F by name. F takes the CPU and the
 * (translation time constant) operands of the instruction.
 *
 * Unlike WrappedInstruction, F need not be extern "C" or exported, and nothing
 * is added to the parent context: all objects are created in the child context
 * of the translating JIT. Used for the (generated) V extension.
 */
template <auto F, typename R, typename... Args>
struct PointerCall<F, R (*)(CPU *, Args...)> {
  template <typename JIT, typename... CallArgs>
  static auto jit_add(JIT &jit, CPU &cpu, char const *name,
                      unsigned const pc_increment, CallArgs const... args)
      -> void {
    static_assert(sizeof...(Args) == sizeof...(CallArgs),
                  "Invalid number of arguments");
    static_assert((std::is_integral_v<std::remove_cvref_t<Args>> && ...),
                  "Only integral operands are supported");

    if (!jit.enabled) {
      return;
    }

    auto *const context = jit.context;
    auto *jit_block = jit.prelude(name);

    // Function pointer type, created in the child context
    auto param_types = std::array<gcc_jit_type *, sizeof...(Args) + 1>{
        gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID_PTR),
        JITType<std::remove_cvref_t<Args>>::get(context)...};
    auto *const fun_ptr_type = gcc_jit_context_new_function_ptr_type(
        context, nullptr, JITType<R>::get(context), param_types.size(),
        param_types.data(), 0);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto *const fun_ptr = gcc_jit_context_new_rvalue_from_ptr(
        context, fun_ptr_type, reinterpret_cast<void *>(F));

    auto jit_args = std::array<gcc_jit_rvalue *, sizeof...(Args) + 1>{
        gcc_jit_context_new_rvalue_from_ptr(context, param_types[0], &cpu),
        gcc_jit_context_new_rvalue_from_long(
            context, JITType<std::remove_cvref_t<Args>>::get(context),
            static_cast<long>(
                static_cast<std::remove_cvref_t<Args>>(args)))...};

    gcc_jit_block_add_eval(
        jit_block, nullptr,
        gcc_jit_context_new_call_through_ptr(context, nullptr, fun_ptr,
                                             jit_args.size(), jit_args.data()));

    jit.postlude_rel(cpu, jit_block, pc_increment);
  }
};

template <auto F, typename Signature = decltype(F)> class WrappedInstruction;

/**
 * @brief Translates an instruction into a call of F, which takes the CPU and
 * the (translation time constant) operands of the instruction.
 *
 * The function is imported into the parent context, so it has to be
 * constructed before the parent context is compiled. Translation then only
 * creates objects in the child context of the translating JIT.
 */
template <auto F, typename R, typename... Args>
class WrappedInstruction<F, R (*)(CPU *, Args...)> {
private:
  // --- Private variables ---
  char const *name_;
  gcc_jit_function *jit_fun_;
  unsigned pc_increment_;

  // --- Private functions ---
  template <typename JIT, typename T>
  static auto process_arg(JIT &jit, T const arg) -> gcc_jit_rvalue * {
    // Argument conversion
    if constexpr (std::is_integral_v<T>) {
      // Exactly the parameter type, libgccjit rejects mismatching types
      return gcc_jit_context_new_rvalue_from_long(
          jit.context, JITType<T>::get(jit.context), static_cast<long>(arg));
    } else if constexpr (std::is_pointer_v<T>) {
      // For now all pointers are just void*
      return gcc_jit_context_new_rvalue_from_ptr(
          jit.context, jit.parent->types.void_ptr_type,
          // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
          const_cast<void *>(static_cast<void const *>(arg)));
    } else {
      static_assert(false, "Invalid argument type");
    }
  }

public:
  // --- Public functions ---
  WrappedInstruction() = delete;
  WrappedInstruction(gcc_jit_context *context, char const *name,
                     unsigned const pc_increment)
      : name_(name), jit_fun_(jit_import<F>(context, name)),
        pc_increment_(pc_increment) {}

  /**
   * @brief Translate the instruction at cpu.pc into a call of F with the given
   * operands. Call before the PC is updated.
   */
  template <typename JIT, typename... CallArgs>
  auto jit_add(JIT &jit, CPU &cpu, CallArgs const... args) const -> void {
    static_assert(sizeof...(Args) == sizeof...(CallArgs),
                  "Invalid number of arguments");
    static_assert((std::is_convertible_v<CallArgs, Args> && ...),
                  "Incompatible argument types");

    if (!jit.enabled) {
      return;
    }

    auto *jit_block = jit.prelude(name_);

    // Operands are converted to the parameter types of F first, so that the
    // rvalue types match the imported function
    std::array<gcc_jit_rvalue *, sizeof...(Args) + 1> jit_args{
        process_arg(jit, &cpu),
        process_arg(jit, static_cast<std::remove_cvref_t<Args>>(args))...};

    gcc_jit_block_add_eval(jit_block, nullptr,
                           gcc_jit_context_new_call(jit.context, nullptr,
                                                    jit_fun_, jit_args.size(),
                                                    jit_args.data()));

    jit.postlude_rel(cpu, jit_block, pc_increment_);
  }
};
} // namespace gccjit
#endif
