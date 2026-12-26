/**
 * @file
 * @author Daniel Schloms
 * @brief Generic JIT wrapper for simple instructions, which are translated as
 * a call to their implementation through a constant function pointer.
 */

#pragma once

#ifndef INTERPRETED
#include <array>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <type_traits>

namespace gccjit {

/// The libgccjit type of T (pointers: void *)
template <typename T> struct JITType {
  /// The type, in context @a ctx. register_types() has to create it as well,
  /// see JITTypes.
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
    } else if constexpr (std::is_same_v<U, double>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_DOUBLE);
    } else if constexpr (std::is_same_v<U, void>) {
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_VOID);
    } else if constexpr (std::is_enum_v<U>) {
      return JITType<std::underlying_type_t<U>>::get(ctx);
    } else if constexpr (std::is_pointer_v<U>) {
      // All pointers are passed as void *
      return gcc_jit_context_get_type(ctx, GCC_JIT_TYPE_VOID_PTR);
    } else {
      static_assert(false, "[JIT] Error, unsupported JIT type");
    }
  }
};

template <auto F, typename Signature = decltype(F)> struct PointerCall;

/**
 * @brief Translates an instruction into a call of F through a constant function
 * pointer, i.e. without importing F by name. F takes the CPU and the
 * (translation time constant) operands of the instruction. If it returns false,
 * or an enum value other than 0, the instruction was not completed: the block
 * is left, and the interpreter repeats the instruction, which has to fail
 * again, and takes the trap.
 *
 * F need not be extern "C" or exported, and nothing is added to the parent
 * context: all objects are created in the child context of the translating
 * JIT. Used for the F and (generated) V extensions.
 */
template <auto F, typename R, typename... Args>
struct PointerCall<F, R (*)(CPU *, Args...)> {
  /// Record the call into @a jit (if enabled), with the PC increment.
  /// ReadsCount: F reads CPU::instruction_count.
  template <bool ReadsCount, typename JIT, typename... CallArgs>
  static auto jit_add(JIT &jit, CPU &cpu, char const *name,
                      unsigned const pc_increment,
                      GuestRegisters const registers, CallArgs const... args)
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
#ifdef PRINT_RW
    jit.trace_call();
#endif
    if constexpr (ReadsCount) {
      jit.publish_instruction_count(jit_block);
    }

    // Function pointer type, created in the child context
    auto param_types = std::array<gcc_jit_type *, sizeof...(Args) + 1>{
        gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID_PTR),
        JITType<std::remove_cvref_t<Args>>::get(context)...};
    auto *const fun_ptr_type = gcc_jit_context_new_function_ptr_type(
        context, nullptr, JITType<R>::get(context), param_types.size(),
        param_types.data(), 0);
    // libgccjit takes the address of F as a data pointer
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto *const fun_address = reinterpret_cast<void *>(F);
    auto *const fun_ptr =
        gcc_jit_context_new_rvalue_from_ptr(context, fun_ptr_type, fun_address);

    auto jit_args = std::array<gcc_jit_rvalue *, sizeof...(Args) + 1>{
        gcc_jit_context_new_rvalue_from_ptr(context, param_types[0], &cpu),
        gcc_jit_context_new_rvalue_from_long(
            context, JITType<std::remove_cvref_t<Args>>::get(context),
            static_cast<long>(
                static_cast<std::remove_cvref_t<Args>>(args)))...};

    // F accesses the guest registers through the CPU
    auto *const call = gcc_jit_context_new_call_through_ptr(
        context, nullptr, fun_ptr, jit_args.size(), jit_args.data());
    if constexpr (std::is_same_v<R, bool> || std::is_enum_v<R>) {
      auto *const type = JITType<R>::get(context);
      auto *const result =
          gcc_jit_function_new_temp(jit.function, nullptr, type);
      jit.add_call_with_registers(jit_block, call, registers, result);
      auto *success = gcc_jit_lvalue_as_rvalue(result);
      if constexpr (std::is_enum_v<R>) {
        success = gcc_jit_context_new_comparison(
            context, nullptr, GCC_JIT_COMPARISON_EQ, success,
            gcc_jit_context_zero(context, type));
      }
      auto *const exit_block =
          gcc_jit_function_new_block(jit.function, "call_done");
      gcc_jit_block_end_with_conditional(
          jit_block, nullptr, success, exit_block, jit.get_leave_exit(cpu.pc));
      jit.postlude_rel(cpu, jit_block, pc_increment, exit_block);
    } else {
      jit.add_call_with_registers(jit_block, call, registers);
      jit.postlude_rel(cpu, jit_block, pc_increment);
    }
  }
};

#ifdef PRINT_RW
/// The x register of an operand or result, x0 if it is none
constexpr auto traced_register(XReg const reg) -> reg_t { return reg.n; }
/// Not traced
constexpr auto traced_register(FReg /*reg*/) -> reg_t { return zero; }
/// An immediate
constexpr auto traced_register(reg_t /*value*/) -> reg_t { return zero; }
#endif

/// The value of an operand of GCCJIT::translate_value_call()
inline auto operand_rval(GCCJIT &jit, FReg const reg) -> gcc_jit_rvalue * {
  return jit.freg_rval(static_cast<unsigned>(reg.n));
}
/// The value of an operand of GCCJIT::translate_value_call()
inline auto operand_rval(GCCJIT &jit, XReg const reg) -> gcc_jit_rvalue * {
  return jit.reg_rval(static_cast<unsigned>(reg.n));
}
/// The value of an operand of GCCJIT::translate_value_call()
inline auto operand_rval(GCCJIT const &jit, reg_t const value)
    -> gcc_jit_rvalue * {
  return jit.imm_rval(value, false);
}
/// The register for its result
inline auto result_lval(GCCJIT &jit, FReg const reg) -> gcc_jit_lvalue * {
  return jit.freg_lval(static_cast<unsigned>(reg.n));
}
/// The register for its result
inline auto result_lval(GCCJIT &jit, XReg const reg) -> gcc_jit_lvalue * {
  return jit.reg_lval(static_cast<unsigned>(reg.n));
}

template <auto F, typename Rd, typename... Operands>
auto GCCJIT::translate_value_call(CPU &cpu, char const *const name,
                                  reg_t const pc_increment, Rd rd,
                                  Operands... operands) -> void {
  [this, &cpu, name, pc_increment, rd,
   operands...]<typename Result, typename... Args>(
      Result (*const callee)(CPU *, Args...)) -> void {
    static_assert(sizeof...(Args) == sizeof...(Operands),
                  "Invalid number of operands");
    auto *const jit_block = prelude(name);
#ifdef PRINT_RW
    trace_registers(jit_block, {traced_register(operands)...},
                    traced_register(rd));
#endif
    auto param_types = std::array<gcc_jit_type *, sizeof...(Args) + 1>{
        gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID_PTR),
        JITType<Args>::get(context)...};
    auto *const function_type = gcc_jit_context_new_function_ptr_type(
        context, nullptr, JITType<Result>::get(context), param_types.size(),
        param_types.data(), 0);
    auto *const function_ptr = gcc_jit_context_new_rvalue_from_ptr(
        context, function_type,
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        reinterpret_cast<void *>(callee));
    auto args = std::array<gcc_jit_rvalue *, sizeof...(Args) + 1>{
        gcc_jit_context_new_rvalue_from_ptr(context, param_types[0], &cpu),
        operand_rval(*this, operands)...};
    gcc_jit_block_add_assignment(
        jit_block, nullptr, result_lval(*this, rd),
        gcc_jit_context_new_call_through_ptr(context, nullptr, function_ptr,
                                             args.size(), args.data()));
    postlude_rel(cpu, jit_block, pc_increment);
  }(F);
}

template <auto F, typename... Args>
auto GCCJIT::translate_call(CPU &cpu, char const *const name,
                            reg_t const pc_increment,
                            GuestRegisters const registers, Args const... args)
    -> void {
  PointerCall<F>::template jit_add<false>(*this, cpu, name, pc_increment,
                                          registers, args...);
}

template <auto F, typename... Args>
auto GCCJIT::translate_counter_call(CPU &cpu, char const *const name,
                                    reg_t const pc_increment,
                                    GuestRegisters const registers,
                                    Args const... args) -> void {
  PointerCall<F>::template jit_add<true>(*this, cpu, name, pc_increment,
                                         registers, args...);
}

} // namespace gccjit
#endif
