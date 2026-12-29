/**
 * @file
 * @author Daniel Schloms
 * @brief This file emits the register and memory trace of translated code
 * (PRINT_RW, built with -pp), in the format of the interpreter
 * (CPU::trace_read(), CPU::trace_write() and print_trace()).
 */

#ifdef PRINT_RW
#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <initializer_list>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <print>
#include <string>

namespace gccjit {

namespace {
// printf formats: register name and value (hexadecimal, unsigned, signed)
#if MACHV_XLEN == 64
constexpr auto const *read_format = "Read %s -> [ 0x%lx | %lu | %li ]\n";
constexpr auto const *write_format = "Write %s <- [ 0x%lx | %lu | %li ]\n";
#else
constexpr auto const *read_format = "Read %s -> [ 0x%x | %u | %i ]\n";
constexpr auto const *write_format = "Write %s <- [ 0x%x | %u | %i ]\n";
#endif

/// Called by compiled code
auto print_and_clear(std::string *const trace) -> void {
  std::print("{}", *trace);
  trace->clear();
}
} // namespace

auto GCCJIT::trace_registers(gcc_jit_block *const block,
                             std::initializer_list<reg_t> const sources,
                             reg_t const rd) -> void {
  for (auto const reg : sources) {
    if (reg == zero) {
      continue;
    }
    auto *const value =
        gcc_jit_function_new_temp(function, nullptr, parent->types.reg_type);
    gcc_jit_block_add_assignment(block, nullptr, value, reg_rval(reg));
    traced_reads_.push_back({.reg = reg, .value = value});
  }
  traced_rd_ = rd;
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
                            char const *const format, reg_t const reg,
                            gcc_jit_rvalue *const value) const -> void {
  auto args = std::to_array({
      gcc_jit_context_new_string_literal(context, format),
      gcc_jit_context_new_string_literal(context, abi_name_table.at(reg)),
      value,
      value,
      value,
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
  for (auto const &[reg, value] : traced_reads_) {
    print_register(block, read_format, reg, gcc_jit_lvalue_as_rvalue(value));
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
  if (traced_rd_ != zero) {
    print_register(block, write_format, traced_rd_, reg_rval(traced_rd_));
  }
  traced_rd_ = zero;
  if (traces_memory_) {
    print_recorded(block, MMU::traced_writes);
  }
  traces_memory_ = false;
}

} // namespace gccjit
#endif
