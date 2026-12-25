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

/// Sign of the result of fsgnj, which is otherwise the first operand
enum class SignOp : uint8_t {
  copy,   ///< fsgnj: the sign of the second operand
  negate, ///< fsgnjn: the opposite sign
  xor_,   ///< fsgnjx: the signs of both operands, xor
};

/// Operations of the AMO instructions: M[rs1] = M[rs1] op rs2
enum class AmoOp : uint8_t { swap, add, xor_, and_, or_, min, max, minu, maxu };

/// Comparisons of slt[i][u] and the branches
enum class Cmp : uint8_t { eq, ne, lt, ltu, ge, geu };

/// Whether the comparison treats its operands as signed
constexpr auto is_signed_cmp(Cmp const cmp) -> bool {
  return cmp == Cmp::lt || cmp == Cmp::ge;
}

/// @name Zicsr operations
/// op_bits of shape::zicsr(), insn_csr_float() and translate_csr(): the
/// operation in bits 0-1, csr_op_imm if the source is zimm5, not a register.
///@{
inline constexpr reg_t csr_op_rw = 0;
inline constexpr reg_t csr_op_rs = 1;
inline constexpr reg_t csr_op_rc = 2;
inline constexpr reg_t csr_op_imm = 4;
///@}

namespace detail {

/// Semantics of an XLEN wide operation on Bits wide operands (U: unsigned
/// integer of Bits bits)
template <typename U>
constexpr auto eval_bits(Op const op, U const lhs, U const rhs) -> U {
  using S = std::make_signed_t<U>;
  // Twice as wide, for the high bits of products
  using Wide = std::conditional_t<sizeof(U) == 4, uint64_t, __uint128_t>;
  using WideS = std::make_signed_t<Wide>;
  constexpr auto bits = static_cast<unsigned>(sizeof(U) * 8);
  auto const sa = static_cast<S>(lhs);
  auto const sb = static_cast<S>(rhs);
  // Shifts only use the low log2(bits) bits of the shift amount
  auto const shamt = rhs & (bits - 1);
  // Most negative value / -1, which traps on some hosts
  auto const overflow = sb == -1 && sa == std::numeric_limits<S>::min();
  switch (op) {
  case Op::add:
    return lhs + rhs;
  case Op::sub:
    return lhs - rhs;
  case Op::and_:
    return lhs & rhs;
  case Op::or_:
    return lhs | rhs;
  case Op::xor_:
    return lhs ^ rhs;
  case Op::sll:
    return lhs << shamt;
  case Op::srl:
    return lhs >> shamt;
  case Op::sra:
    // NOLINTNEXTLINE(bugprone-signed-bitwise): an arithmetic shift
    return static_cast<U>(sa >> shamt);
  case Op::mul:
    return lhs * rhs;
  case Op::mulh:
    // NOLINTNEXTLINE(bugprone-signed-bitwise): the signed high half
    return static_cast<U>((static_cast<WideS>(sa) * static_cast<WideS>(sb)) >>
                          bits);
  case Op::mulhsu:
    // rs1 is sign extended, rs2 zero extended. The product of both always
    // fits into the wide type, so it can be computed modulo 2^(2 * bits)
    return static_cast<U>(
        (static_cast<Wide>(static_cast<WideS>(sa)) * static_cast<Wide>(rhs)) >>
        bits);
  case Op::mulhu:
    return static_cast<U>((static_cast<Wide>(lhs) * static_cast<Wide>(rhs)) >>
                          bits);
  case Op::div:
    if (rhs == 0) [[unlikely]] {
      return static_cast<U>(-1);
    }
    return overflow ? lhs : static_cast<U>(sa / sb);
  case Op::divu:
    return rhs == 0 ? static_cast<U>(-1) : lhs / rhs;
  case Op::rem:
    if (rhs == 0) [[unlikely]] {
      return lhs;
    }
    return overflow ? 0 : static_cast<U>(sa % sb);
  case Op::remu:
    return rhs == 0 ? lhs : lhs % rhs;
  default:
    std::unreachable();
  }
}

} // namespace detail

/// Semantics of an operation
constexpr auto eval(Op const op, reg_t const lhs, reg_t const rhs) -> reg_t {
  if (is_word(op)) {
    auto const result = detail::eval_bits<uint32_t>(
        base_op(op), static_cast<uint32_t>(lhs), static_cast<uint32_t>(rhs));
    return static_cast<reg_t>(
        static_cast<signed_reg_t>(static_cast<int32_t>(result)));
  }
  return detail::eval_bits<reg_t>(op, lhs, rhs);
}

/// Semantics of an AMO, with the value in memory @a old. The operands of word
/// AMOs are sign extended, which keeps the order of signed and unsigned words.
constexpr auto eval(AmoOp const op, reg_t const old, reg_t const src) -> reg_t {
  auto const sold = static_cast<signed_reg_t>(old);
  auto const ssrc = static_cast<signed_reg_t>(src);
  switch (op) {
  case AmoOp::swap:
    return src;
  case AmoOp::add:
    return old + src;
  case AmoOp::xor_:
    return old ^ src;
  case AmoOp::and_:
    return old & src;
  case AmoOp::or_:
    return old | src;
  case AmoOp::min:
    return sold < ssrc ? old : src;
  case AmoOp::max:
    return sold > ssrc ? old : src;
  case AmoOp::minu:
    return old < src ? old : src;
  case AmoOp::maxu:
    return old > src ? old : src;
  default:
    std::unreachable();
  }
}

/// Semantics of a comparison
constexpr auto eval(Cmp const cmp, reg_t const lhs, reg_t const rhs) -> bool {
  auto const sa = static_cast<signed_reg_t>(lhs);
  auto const sb = static_cast<signed_reg_t>(rhs);
  switch (cmp) {
  case Cmp::eq:
    return lhs == rhs;
  case Cmp::ne:
    return lhs != rhs;
  case Cmp::lt:
    return sa < sb;
  case Cmp::ltu:
    return lhs < rhs;
  case Cmp::ge:
    return sa >= sb;
  case Cmp::geu:
    return lhs >= rhs;
  default:
    std::unreachable();
  }
}
