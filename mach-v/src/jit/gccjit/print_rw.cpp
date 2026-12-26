/**
 * @file
 * @author Daniel Schloms
 * @brief This file emits the register trace of translated code (PRINT_RW, built
 * with -pp), in the format of the interpreter (CPU::trace_read(),
 * CPU::trace_write() and print_trace()).
 */

#ifdef PRINT_RW
#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <initializer_list>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>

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

auto GCCJIT::print_reads(gcc_jit_block *const block) -> void {
  for (auto const &[reg, value] : traced_reads_) {
    print_register(block, read_format, reg, gcc_jit_lvalue_as_rvalue(value));
  }
  traced_reads_.clear();
}

auto GCCJIT::print_write(gcc_jit_block *const block) -> void {
  if (traced_rd_ != zero) {
    print_register(block, write_format, traced_rd_, reg_rval(traced_rd_));
  }
  traced_rd_ = zero;
}

} // namespace gccjit
#endif
