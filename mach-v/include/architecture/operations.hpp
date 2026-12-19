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
#include <type_traits>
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
  // RV64 word operations: on the low 32 bits of the operands, the 32 bit
  // result is sign extended
  addw,
  subw,
  sllw,
  srlw,
  sraw,
  mulw,
  divw,
  divuw,
  remw,
  remuw,
};

/// Whether the operation is a word operation (RV64 *w)
constexpr auto is_word(Op const op) -> bool { return op >= Op::addw; }

/// The XLEN wide operation of a word operation, which it does on 32 bits
constexpr auto base_op(Op const op) -> Op {
  switch (op) {
  case Op::addw:
    return Op::add;
  case Op::subw:
    return Op::sub;
  case Op::sllw:
    return Op::sll;
  case Op::srlw:
    return Op::srl;
  case Op::sraw:
    return Op::sra;
  case Op::mulw:
    return Op::mul;
  case Op::divw:
    return Op::div;
  case Op::divuw:
    return Op::divu;
  case Op::remw:
    return Op::rem;
  case Op::remuw:
    return Op::remu;
  default:
    return op;
  }
}

/// Whether the operation is one of M (multiplication, division)
constexpr auto is_mul_div(Op const op) -> bool {
  auto const base = base_op(op);
  return base >= Op::mul && base <= Op::remu;
}

/// Whether the operation has an immediate form (op_ri)
constexpr auto has_imm_form(Op const op) -> bool {
  auto const base = base_op(op);
  return base <= Op::sra && base != Op::sub && op != Op::subw;
}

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

namespace detail {

/// Semantics of an XLEN wide operation on Bits wide operands (U: unsigned
/// integer of Bits bits)
template <typename U>
constexpr auto eval_bits(Op const op, U const a, U const b) -> U {
  using S = std::make_signed_t<U>;
  // Twice as wide, for the high bits of products
  using Wide = std::conditional_t<sizeof(U) == 4, uint64_t, __uint128_t>;
  using WideS = std::make_signed_t<Wide>;
  constexpr auto bits = static_cast<unsigned>(sizeof(U) * 8);
  auto const sa = static_cast<S>(a);
  auto const sb = static_cast<S>(b);
  // Shifts only use the low log2(bits) bits of the shift amount
  auto const shamt = b & (bits - 1);
  // Most negative value / -1, which traps on some hosts
  auto const overflow = sb == -1 && sa == std::numeric_limits<S>::min();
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
    return static_cast<U>(sa >> shamt);
  case Op::mul:
    return a * b;
  case Op::mulh:
    return static_cast<U>((static_cast<WideS>(sa) * static_cast<WideS>(sb)) >>
                          bits);
  case Op::mulhsu:
    // rs1 is sign extended, rs2 zero extended. The product of both always
    // fits into the wide type, so it can be computed modulo 2^(2 * bits)
    return static_cast<U>(
        (static_cast<Wide>(static_cast<WideS>(sa)) * static_cast<Wide>(b)) >>
        bits);
  case Op::mulhu:
    return static_cast<U>((static_cast<Wide>(a) * static_cast<Wide>(b)) >>
                          bits);
  case Op::div:
    if (b == 0) [[unlikely]] {
      return static_cast<U>(-1);
    }
    return overflow ? a : static_cast<U>(sa / sb);
  case Op::divu:
    return b == 0 ? static_cast<U>(-1) : a / b;
  case Op::rem:
    if (b == 0) [[unlikely]] {
      return a;
    }
    return overflow ? 0 : static_cast<U>(sa % sb);
  case Op::remu:
    return b == 0 ? a : a % b;
  default:
    std::unreachable();
  }
}

} // namespace detail

/// Semantics of an operation
constexpr auto eval(Op const op, reg_t const a, reg_t const b) -> reg_t {
  if (is_word(op)) {
    auto const result = detail::eval_bits<uint32_t>(
        base_op(op), static_cast<uint32_t>(a), static_cast<uint32_t>(b));
    return static_cast<reg_t>(
        static_cast<signed_reg_t>(static_cast<int32_t>(result)));
  }
  return detail::eval_bits<reg_t>(op, a, b);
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
