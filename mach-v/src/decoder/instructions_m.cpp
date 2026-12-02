/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V M extension.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <limits>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// --- Private globals ---

constexpr auto pc_increment = 4;

// --- Private function declarations ---

namespace {
// Whether dividend / divisor overflows, i.e. the most negative value / -1
constexpr auto is_signed_overflow(signed_reg_t const dividend,
                                  signed_reg_t const divisor) -> bool {
  return divisor == -1 && dividend == std::numeric_limits<signed_reg_t>::min();
}
} // namespace

// --- Public function definitions ---

auto insn_div(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  auto const dividend = static_cast<signed_reg_t>(cpu.read_reg(rs1));
  auto const divisor = static_cast<signed_reg_t>(cpu.read_reg(rs2));
  [[unlikely]] if (divisor == 0) {
    cpu.write_reg(rd, static_cast<reg_t>(-1));
  } else if (is_signed_overflow(dividend, divisor)) [[unlikely]] {
    // Most negative value / -1, which traps on some hosts
    cpu.write_reg(rd, static_cast<reg_t>(dividend));
  } else {
    cpu.write_reg(rd, dividend / divisor);
  }
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    div {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_div(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_DIVIDE, true);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_divu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const rs2) -> void {
  auto const dividend = cpu.read_reg(rs1);
  auto const divisor = cpu.read_reg(rs2);
  [[unlikely]] if (divisor == 0) {
    cpu.write_reg(rd, static_cast<reg_t>(-1));
  } else {
    cpu.write_reg(rd, dividend / divisor);
  }
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    divu {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_div(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_DIVIDE, false);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_rem(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  auto const dividend = static_cast<signed_reg_t>(cpu.read_reg(rs1));
  auto const divisor = static_cast<signed_reg_t>(cpu.read_reg(rs2));
  [[unlikely]] if (divisor == 0) {
    cpu.write_reg(rd, static_cast<reg_t>(dividend));
  } else if (is_signed_overflow(dividend, divisor)) [[unlikely]] {
    // Most negative value % -1, which traps on some hosts
    cpu.write_reg(rd, 0);
  } else {
    cpu.write_reg(rd, dividend % divisor);
  }
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    rem {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_div(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_MODULO, true);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_remu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const rs2) -> void {
  auto const dividend = cpu.read_reg(rs1);
  auto const divisor = cpu.read_reg(rs2);
  [[unlikely]] if (divisor == 0) {
    cpu.write_reg(rd, dividend);
  } else {
    cpu.write_reg(rd, dividend % divisor);
  }
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    remu {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_div(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_MODULO, false);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_mul(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
              reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, cpu.read_reg(rs1) * cpu.read_reg(rs2));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    mul {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_binary(cpu, rs1, rs2, rd, GCC_JIT_BINARY_OP_MULT, false,
                         pc_increment);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_mulh(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
               reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(
      rd, static_cast<reg_t>(
              (static_cast<wide_signed_reg_t>(cpu.read_reg_signed(rs1)) *
               static_cast<wide_signed_reg_t>(cpu.read_reg_signed(rs2))) >>
              XLEN));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    mulh {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_mulh(cpu, rs1, rs2, rd, true, true);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_mulhsu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                 reg_t const rs1, reg_t const rs2) -> void {
  // rs1 is sign extended, rs2 zero extended. The product of both always fits
  // into the wide type, so it can be computed modulo 2^(2 * XLEN)
  auto const product = static_cast<wide_reg_t>(static_cast<wide_signed_reg_t>(
                           cpu.read_reg_signed(rs1))) *
                       static_cast<wide_reg_t>(cpu.read_reg(rs2));
  cpu.write_reg(rd, static_cast<reg_t>(product >> XLEN));
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    mulhsu {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_mulh(cpu, rs1, rs2, rd, true, false);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}

auto insn_mulhu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const rd,
                reg_t const rs1, reg_t const rs2) -> void {
  cpu.write_reg(rd, (static_cast<wide_reg_t>(cpu.read_reg(rs1)) *
                     static_cast<wide_reg_t>(cpu.read_reg(rs2))) >>
                        XLEN);
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    mulhu {}, {}, {}", abi_name_table[rd],
                                abi_name_table[rs1], abi_name_table[rs2]);
#endif
#ifndef INTERPRETED
  if (rd != zero) {
    jit.translate_mulh(cpu, rs1, rs2, rd, false, false);
  } else {
    jit.translate_nop(cpu, pc_increment);
  }
#endif
  cpu.write_pc_rel(pc_increment);
}