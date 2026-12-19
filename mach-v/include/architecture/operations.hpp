/**
 * @file
 * @author Daniel Schloms
 * @brief Integer operations and comparisons of the RISC-V instructions, and
 * their semantics.
 *
 * The instruction semantics (instructions_common.hpp) execute them with eval(),
 * translators (jit/translator.hpp) receive them as they are and map them to
 * their own representation.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cstdint>
#include <limits>
#include <utility>

/// Integer operations rd = rs1 op rs2 (or rs1 op imm)
enum class Op : uint8_t {
  add,
  sub,
  and_,
  or_,
  xor_,
  sll,
  srl,
  sra,
  mul,
  mulh,
  mulhsu,
  mulhu,
  div,
  divu,
  rem,
  remu,
};

/// Comparisons of slt[i][u] and the branches
enum class Cmp : uint8_t { eq, ne, lt, ltu, ge, geu };

/// Whether the comparison treats its operands as signed
constexpr auto is_signed(Cmp const cmp) -> bool {
  return cmp == Cmp::lt || cmp == Cmp::ge;
}

// Zicsr operations (op_bits of shape::zicsr, insn_csr_float, translate_csr),
// bits 0-1
inline constexpr reg_t csr_op_rw = 0;
inline constexpr reg_t csr_op_rs = 1;
inline constexpr reg_t csr_op_rc = 2;
// Set if the source is an immediate (zimm5) instead of a register index
inline constexpr reg_t csr_op_imm = 4;

/// Semantics of an operation
constexpr auto eval(Op const op, reg_t const a, reg_t const b) -> reg_t {
  auto const sa = static_cast<signed_reg_t>(a);
  auto const sb = static_cast<signed_reg_t>(b);
  // Shifts only use the low log2(XLEN) bits of the shift amount
  auto const shamt = b & (XLEN - 1);
  // Most negative value / -1, which traps on some hosts
  auto const overflow =
      sb == -1 && sa == std::numeric_limits<signed_reg_t>::min();
  switch (op) {
  case Op::add:
    return a + b;
  case Op::sub:
    return a - b;
  case Op::and_:
    return a & b;
  case Op::or_:
    return a | b;
  case Op::xor_:
    return a ^ b;
  case Op::sll:
    return a << shamt;
  case Op::srl:
    return a >> shamt;
  case Op::sra:
    return static_cast<reg_t>(sa >> shamt);
  case Op::mul:
    return a * b;
  case Op::mulh:
    return static_cast<reg_t>((static_cast<wide_signed_reg_t>(sa) *
                               static_cast<wide_signed_reg_t>(sb)) >>
                              XLEN);
  case Op::mulhsu:
    // rs1 is sign extended, rs2 zero extended. The product of both always
    // fits into the wide type, so it can be computed modulo 2^(2 * XLEN)
    return static_cast<reg_t>(
        (static_cast<wide_reg_t>(static_cast<wide_signed_reg_t>(sa)) *
         static_cast<wide_reg_t>(b)) >>
        XLEN);
  case Op::mulhu:
    return static_cast<reg_t>(
        (static_cast<wide_reg_t>(a) * static_cast<wide_reg_t>(b)) >> XLEN);
  case Op::div:
    if (b == 0) [[unlikely]] {
      return static_cast<reg_t>(-1);
    }
    return overflow ? a : static_cast<reg_t>(sa / sb);
  case Op::divu:
    return b == 0 ? static_cast<reg_t>(-1) : a / b;
  case Op::rem:
    if (b == 0) [[unlikely]] {
      return a;
    }
    return overflow ? 0 : static_cast<reg_t>(sa % sb);
  case Op::remu:
    return b == 0 ? a : a % b;
  default:
    std::unreachable();
  }
}

/// Semantics of a comparison
constexpr auto eval(Cmp const cmp, reg_t const a, reg_t const b) -> bool {
  auto const sa = static_cast<signed_reg_t>(a);
  auto const sb = static_cast<signed_reg_t>(b);
  switch (cmp) {
  case Cmp::eq:
    return a == b;
  case Cmp::ne:
    return a != b;
  case Cmp::lt:
    return sa < sb;
  case Cmp::ltu:
    return a < b;
  case Cmp::ge:
    return sa >= sb;
  case Cmp::geu:
    return a >= b;
  default:
    std::unreachable();
  }
}
