/**
 * @file
 * @author Daniel Schloms
 * @brief This file emits the register and memory access trace of translated
 * code (PRINT_RW, built with -pp).
 */

#ifdef PRINT_RW
#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>

namespace gccjit {

namespace {
// printf formats of register values (hexadecimal, unsigned, signed), register
// indices and addresses, which are reg_t
#if MACHV_XLEN == 64
constexpr auto const *write_reg_format = "Write %s <- [ 0x%lx | %lu | %li ]\n";
constexpr auto const *read_reg_format = "Read %s -> [ 0x%lx | %lu | %li ]\n";
constexpr auto const *read_two_format =
    "Read x%lu -> [ 0x%lx | %lu | %li ]\nRead x%lu -> [ 0x%lx | %lu | %li ]\n";
constexpr auto const *read_mem_format =
    "Read M[0x%lx] -> [ 0x%lx | %lu | %li ]\n";
constexpr auto const *write_mem_format =
    "Write M[0x%lx] <- [ 0x%lx | %lu | %li ]\n";
#else
constexpr auto const *write_reg_format = "Write %s <- [ 0x%x | %u | %i ]\n";
constexpr auto const *read_reg_format = "Read %s -> [ 0x%x | %u | %i ]\n";
constexpr auto const *read_two_format =
    "Read x%u -> [ 0x%x | %u | %i ]\nRead x%u -> [ 0x%x | %u | %i ]\n";
constexpr auto const *read_mem_format = "Read M[0x%x] -> [ 0x%x | %u | %i ]\n";
constexpr auto const *write_mem_format =
    "Write M[0x%x] <- [ 0x%x | %u | %i ]\n";
#endif
} // namespace

auto GCCJIT::print_write(gcc_jit_block *block, unsigned const rd) -> void {
  if (rd != zero) {
    auto *format =
        gcc_jit_context_new_string_literal(context, write_reg_format);
    // auto *rd_reg = imm_rval(rd, false);
    auto *rd_reg =
        gcc_jit_context_new_string_literal(context, abi_name_table[rd]);
    auto *rd_uval = reg_rval(rd);
    auto args = std::to_array({format, rd_reg, rd_uval, rd_uval, rd_uval});
    gcc_jit_block_add_eval(
        block, nullptr,
        gcc_jit_context_new_call(context, nullptr, parent->functions.jit_printf,
                                 args.size(), args.data()));
  }
}

auto GCCJIT::print_read_two(gcc_jit_block *block, unsigned const rs1,
                            unsigned const rs2) -> void {
  auto *format = gcc_jit_context_new_string_literal(context, read_two_format);
  auto *rs1_reg = imm_rval(rs1, false);
  auto *rs2_reg = imm_rval(rs2, false);
  auto *rs1_uval = reg_rval(rs1);
  auto *rs2_uval = reg_rval(rs2);
  auto args = std::to_array({
      format,
      rs1_reg,
      rs1_uval,
      rs1_uval,
      rs1_uval,
      rs2_reg,
      rs2_uval,
      rs2_uval,
      rs2_uval,
  });
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_read_one(gcc_jit_block *block, unsigned const reg) -> void {
  if (reg != zero) {
    auto *format = gcc_jit_context_new_string_literal(context, read_reg_format);
    // auto *rs1_reg = imm_rval(reg, false);
    auto *rs1_reg =
        gcc_jit_context_new_string_literal(context, abi_name_table[reg]);
    auto *rs1_uval = reg_rval(reg);
    auto args = std::to_array({format, rs1_reg, rs1_uval, rs1_uval, rs1_uval});
    gcc_jit_block_add_eval(
        block, nullptr,
        gcc_jit_context_new_call(context, nullptr, parent->functions.jit_printf,
                                 args.size(), args.data()));
  }
}

auto GCCJIT::print_read_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                            gcc_jit_rvalue *mem_addr) const -> void {
  auto *format = gcc_jit_context_new_string_literal(context, read_mem_format);
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_write_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                             gcc_jit_rvalue *mem_addr) const -> void {
  auto *format = gcc_jit_context_new_string_literal(context, write_mem_format);
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_dash(gcc_jit_block *block) const -> void {

  auto *format = gcc_jit_context_new_string_literal(context, "==========\n");
  auto args = std::to_array({format});
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

} // namespace gccjit
#endif
