/**
 * @file
 * @author Daniel Schloms
 * @brief This file emits the register and memory trace of translated code
 * (PRINT_RW, built with -pp), in the format of the interpreter
 * (isa::State::trace_read(), isa::State::trace_write() and print_trace()).
 */

#ifdef PRINT_RW
#include <array>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <isa/traits.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <print>
#include <string>

namespace gccjit {

namespace {
// printf formats: register name and value (hexadecimal, unsigned, signed)
constexpr bool is_64_bit = sizeof(isa::reg_t) == sizeof(uint64_t);
constexpr auto const *read_format = is_64_bit
                                        ? "Read %s -> [ 0x%lx | %lu | %li ]\n"
                                        : "Read %s -> [ 0x%x | %u | %i ]\n";
constexpr auto const *write_format = is_64_bit
                                         ? "Write %s <- [ 0x%lx | %lu | %li ]\n"
                                         : "Write %s <- [ 0x%x | %u | %i ]\n";

/// Called by compiled code
auto print_and_clear(std::string *const trace) -> void {
  std::print("{}", *trace);
  trace->clear();
}
} // namespace

auto GCCJIT::trace_read(gcc_jit_block *const block, char const *const name,
                        gcc_jit_rvalue *const value) -> void {
  auto *const saved =
      gcc_jit_function_new_temp(function, nullptr, parent->types.reg_type);
  gcc_jit_block_add_assignment(block, nullptr, saved, value);
  traced_reads_.push_back(
      {.name = name, .value = gcc_jit_lvalue_as_rvalue(saved)});
}

auto GCCJIT::trace_memory(gcc_jit_block *const block, gcc_jit_rvalue *address,
                          size_t const n_bytes, bool const is_write) const
    -> void {
  auto const &types = parent->types;
  auto params = std::to_array({types.reg_type, types.u32_type});
  auto *const type = gcc_jit_context_new_function_ptr_type(
      context, nullptr, types.void_type, params.size(), params.data(), 0);
  auto *const function_ptr = gcc_jit_context_new_rvalue_from_ptr(
      context, type,
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      reinterpret_cast<void *>(is_write ? MMU::trace_memory_write
                                        : MMU::trace_memory_read));
  auto args = std::to_array(
      {address, gcc_jit_context_new_rvalue_from_long(
                    context, types.u32_type, static_cast<long>(n_bytes))});
  gcc_jit_block_add_eval(
      block, nullptr,
      gcc_jit_context_new_call_through_ptr(context, nullptr, function_ptr,
                                           args.size(), args.data()));
}

auto GCCJIT::print_register(gcc_jit_block *const block,
                            char const *const format,
                            TracedRegister const &reg) const -> void {
  auto args = std::to_array({
      gcc_jit_context_new_string_literal(context, format),
      gcc_jit_context_new_string_literal(context, reg.name),
      reg.value,
      reg.value,
      reg.value,
  });
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_recorded(gcc_jit_block *const block,
                            std::string &trace) const -> void {
  auto const &types = parent->types;
  auto *param = types.void_ptr_type;
  auto *const type = gcc_jit_context_new_function_ptr_type(
      context, nullptr, types.void_type, 1, &param, 0);
  auto *const function_ptr = gcc_jit_context_new_rvalue_from_ptr(
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      context, type, reinterpret_cast<void *>(print_and_clear));
  auto *arg =
      gcc_jit_context_new_rvalue_from_ptr(context, types.void_ptr_type, &trace);
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call_through_ptr(
                             context, nullptr, function_ptr, 1, &arg));
}

auto GCCJIT::print_reads(gcc_jit_block *const block) -> void {
  if (traced_call_) {
    print_recorded(block, cpu_->state.reads);
  }
  for (auto const &reg : traced_reads_) {
    print_register(block, read_format, reg);
  }
  traced_reads_.clear();
  if (traces_memory_) {
    print_recorded(block, MMU::traced_reads);
  }
}

auto GCCJIT::print_write(gcc_jit_block *const block) -> void {
  if (traced_call_) {
    print_recorded(block, cpu_->state.writes);
  }
  traced_call_ = false;
  if (traced_write_.name != nullptr) {
    print_register(block, write_format, traced_write_);
  }
  traced_write_ = {};
  if (traces_memory_) {
    print_recorded(block, MMU::traced_writes);
  }
  traces_memory_ = false;
}

} // namespace gccjit
#endif
