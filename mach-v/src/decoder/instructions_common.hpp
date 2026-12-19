/**
 * @file
 * @author Daniel Schloms
 * @brief Execution, translation and tracing of the integer instructions (I, M,
 * C, Zicsr) by instruction shape.
 *
 * Every insn_<name> of these extensions calls one helper of this file with its
 * operands. The interpreter semantics, the JIT translation (skipped for writes
 * to x0) and the PRINT_ASM trace of a shape therefore exist only once, and the
 * compressed instructions share them with their 32 bit counterparts. Len is the
 * length of the instruction in bytes (4, or 2 for compressed instructions).
 *
 * The integer operations and comparisons are described by Op and Cmp, which
 * give both the interpreter semantics (eval()) and the JIT translation. Only
 * this file maps them to libgccjit.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <decoder/f_lib.hpp>
#include <decoder/v_lib.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <limits>
#include <mmu/mmu.hpp>
#include <utility/utility.hpp>
#include <utility>
#ifdef PRINT_ASM
#include <format>
#endif
#ifndef INTERPRETED
#include <libgccjit.h>
#endif

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

namespace shape {

// --- Operations ---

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

/// Interpreter semantics of an operation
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

/// Interpreter semantics of a comparison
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

#ifndef INTERPRETED
constexpr auto jit_binary_op(Op const op) -> gcc_jit_binary_op {
  switch (op) {
  case Op::add:
    return GCC_JIT_BINARY_OP_PLUS;
  case Op::sub:
    return GCC_JIT_BINARY_OP_MINUS;
  case Op::and_:
    return GCC_JIT_BINARY_OP_BITWISE_AND;
  case Op::or_:
    return GCC_JIT_BINARY_OP_BITWISE_OR;
  case Op::xor_:
    return GCC_JIT_BINARY_OP_BITWISE_XOR;
  case Op::sll:
    return GCC_JIT_BINARY_OP_LSHIFT;
  case Op::srl:
  case Op::sra:
    return GCC_JIT_BINARY_OP_RSHIFT;
  case Op::mul:
  case Op::mulh:
  case Op::mulhsu:
  case Op::mulhu:
    return GCC_JIT_BINARY_OP_MULT;
  case Op::div:
  case Op::divu:
    return GCC_JIT_BINARY_OP_DIVIDE;
  case Op::rem:
  case Op::remu:
    return GCC_JIT_BINARY_OP_MODULO;
  default:
    std::unreachable();
  }
}

constexpr auto jit_comparison(Cmp const cmp) -> gcc_jit_comparison {
  switch (cmp) {
  case Cmp::eq:
    return GCC_JIT_COMPARISON_EQ;
  case Cmp::ne:
    return GCC_JIT_COMPARISON_NE;
  case Cmp::lt:
  case Cmp::ltu:
    return GCC_JIT_COMPARISON_LT;
  case Cmp::ge:
  case Cmp::geu:
    return GCC_JIT_COMPARISON_GE;
  default:
    std::unreachable();
  }
}

constexpr auto is_signed(Cmp const cmp) -> bool {
  return cmp == Cmp::lt || cmp == Cmp::ge;
}

/// Translate rd = rs1 op rs2, rd != x0
template <Op O, reg_t Len>
inline auto translate_op(CPU &cpu, gccjit::GCCJIT &jit, reg_t const rd,
                         reg_t const rs1, reg_t const rs2) -> void {
  if constexpr (O == Op::mulh || O == Op::mulhsu || O == Op::mulhu) {
    jit.translate_mulh(cpu, rs1, rs2, rd, O != Op::mulhu, O == Op::mulh);
  } else if constexpr (O == Op::div || O == Op::divu || O == Op::rem ||
                       O == Op::remu) {
    static_assert(Len == 4, "translate_div assumes 4 byte instructions");
    jit.translate_div(cpu, rs1, rs2, rd, jit_binary_op(O),
                      O == Op::div || O == Op::rem);
  } else {
    jit.translate_binary(cpu, rs1, rs2, rd, jit_binary_op(O), O == Op::sra,
                         Len);
  }
}
#endif

// --- Tracing ---

#ifdef PRINT_ASM
template <typename... Args>
inline auto trace(CPU &cpu, std::format_string<Args...> const format,
                  Args &&...args) -> void {
  cpu.asm_string += "    ";
  cpu.asm_string += std::format(format, std::forward<Args>(args)...);
}

inline auto abi(reg_t const reg) -> char const * { return abi_name_table[reg]; }

inline auto as_signed(reg_t const value) -> signed_reg_t {
  return static_cast<signed_reg_t>(value);
}
#endif

// Destination of loads into x0. A global instead of a local, as a local whose
// address escapes makes the compiler add a stack protector to the (hot) load
// functions.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
inline reg_t discard_register = 0;

// --- Shapes ---

/// rd = rs1 op rs2
template <Op O, reg_t Len = 4>
[[gnu::always_inline]] inline auto
op_rr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
      [[maybe_unused]] char const *name, reg_t const rd, reg_t const rs1,
      reg_t const rs2) -> void {
  cpu.write_reg(rd, eval(O, cpu.read_reg(rs1), cpu.read_reg(rs2)));
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}, {}", name, abi(rd), abi(rs1), abi(rs2));
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    if (rd != zero) {
      translate_op<O, Len>(cpu, jit, rd, rs1, rs2);
    } else {
      jit.translate_nop(cpu, Len);
    }
  }
#endif
  cpu.write_pc_rel(Len);
}

/// rd = rs1 op imm
template <Op O, reg_t Len = 4>
[[gnu::always_inline]] inline auto
op_ri(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
      [[maybe_unused]] char const *name, reg_t const rd, reg_t const rs1,
      reg_t const imm) -> void {
  static_assert(O <= Op::sra, "No immediate form");
  cpu.write_reg(rd, eval(O, cpu.read_reg(rs1), imm));
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}, {}", name, abi(rd), abi(rs1), as_signed(imm));
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_binary_imm(cpu, rs1, imm, rd, jit_binary_op(O),
                               O == Op::sra, Len);
    } else {
      jit.translate_nop(cpu, Len);
    }
  }
#endif
  cpu.write_pc_rel(Len);
}

/// rd = rs1 cmp rs2 ? 1 : 0
template <Cmp C>
[[gnu::always_inline]] inline auto
set_rr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
       [[maybe_unused]] char const *name, reg_t const rd, reg_t const rs1,
       reg_t const rs2) -> void {
  constexpr reg_t len = 4;
  cpu.write_reg(rd, eval(C, cpu.read_reg(rs1), cpu.read_reg(rs2)) ? 1 : 0);
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}, {}", name, abi(rd), abi(rs1), abi(rs2));
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_binary_cmp(cpu, rs1, rs2, rd, jit_comparison(C),
                               is_signed(C), len);
    } else {
      jit.translate_nop(cpu, len);
    }
  }
#endif
  cpu.write_pc_rel(len);
}

/// rd = rs1 cmp imm ? 1 : 0
template <Cmp C>
[[gnu::always_inline]] inline auto
set_ri(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
       [[maybe_unused]] char const *name, reg_t const rd, reg_t const rs1,
       reg_t const imm) -> void {
  constexpr reg_t len = 4;
  cpu.write_reg(rd, eval(C, cpu.read_reg(rs1), imm) ? 1 : 0);
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}, {}", name, abi(rd), abi(rs1), as_signed(imm));
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_binary_imm_cmp(cpu, rs1, imm, rd, jit_comparison(C),
                                   is_signed(C), len);
    } else {
      jit.translate_nop(cpu, len);
    }
  }
#endif
  cpu.write_pc_rel(len);
}

/// rd = value (a constant at translation time), traced as name rd, imm
template <reg_t Len = 4>
[[gnu::always_inline]] inline auto
assign(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
       [[maybe_unused]] char const *name, reg_t const rd, reg_t const value,
       [[maybe_unused]] reg_t const imm) -> void {
  cpu.write_reg(rd, value);
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}", name, abi(rd), as_signed(imm));
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_assign(cpu, rd, value, Len);
    } else {
      jit.translate_nop(cpu, Len);
    }
  }
#endif
  cpu.write_pc_rel(Len);
}

/// rd = memory[rs1 + offset], Bytes wide, sign or zero extended
template <unsigned Bytes, bool Signed, reg_t Len = 4>
[[gnu::always_inline]] inline auto
load(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
     [[maybe_unused]] char const *name, reg_t const rd, reg_t const rs1,
     reg_t const offset) -> void {
  auto const address = cpu.read_reg(rs1) + offset;
  MMU::mmu_read_to_reg(
      address, rd != zero ? cpu.reg_ptr(rd) : &discard_register, Bytes, Signed);
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}({})", name, abi(rd), as_signed(offset), abi(rs1));
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_load(cpu, rd, rs1, offset, Bytes, Len, Signed);
    } else {
      // TODO: Reading can still cause side effects in memory mapped devices
      jit.translate_nop(cpu, Len);
    }
  }
#endif
  cpu.write_pc_rel(Len);
}

/// memory[rs1 + offset] = rs2, Bytes wide
template <unsigned Bytes, reg_t Len = 4>
[[gnu::always_inline]] inline auto
store(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
      [[maybe_unused]] char const *name, reg_t const rs2, reg_t const rs1,
      reg_t const offset) -> void {
  auto const address = cpu.read_reg(rs1) + offset;
  MMU::mmu_write(address, cpu.reg_ptr(rs2), Bytes);
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}({})", name, abi(rs2), as_signed(offset), abi(rs1));
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    jit.translate_store(cpu, rs2, rs1, offset, Bytes, Len);
  }
#endif
  cpu.write_pc_rel(Len);
}

/// if (rs1 cmp rs2) pc += offset
template <Cmp C, reg_t Len = 4>
[[gnu::always_inline]] inline auto
branch(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
       [[maybe_unused]] char const *name, reg_t const rs1, reg_t const rs2,
       reg_t const offset) -> void {
  auto const taken = eval(C, cpu.read_reg(rs1), cpu.read_reg(rs2));
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {} <0x{:x}>", name, abi(rs1), abi(rs2), cpu.pc + offset);
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    jit.translate_branch(cpu, rs1, rs2, offset, Len, jit_comparison(C),
                         is_signed(C), taken);
  }
#endif
  cpu.write_pc_rel(taken ? offset : Len);
}

/// rd = pc + Len, pc += offset
template <reg_t Len = 4>
[[gnu::always_inline]] inline auto
jal(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
    [[maybe_unused]] char const *name, reg_t const rd, reg_t const offset)
    -> void {
#ifdef PRINT_ASM
  trace(cpu, "{} {}, <0x{:08x}> (PC + {})", name, abi(rd), cpu.pc + offset,
        as_signed(offset));
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    // When using a PC target map, we don't need to stop block creation on PC
    // relative jumps. Jumping into an already compiled block will simply cause
    // a valid direct chain. The only "downside" would be simple infinite loops
    // where we never break out of JIT execution, which are rarely useful
    jit.translate_jal(cpu, rd, offset, Len);
  }
#endif
  cpu.write_reg(rd, cpu.pc + Len);
  cpu.write_pc_rel(offset);
}

/// rd = pc + Len, pc = (rs1 + offset) & ~1. Ends the JIT block.
template <reg_t Len = 4>
[[gnu::always_inline]] inline auto
jalr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
     [[maybe_unused]] char const *name, reg_t const rd, reg_t const rs1,
     reg_t const offset) -> void {
  // The target is read before rd is written, as rd may be rs1
  auto const target = (cpu.read_reg(rs1) + offset) & ~reg_t{1};
  auto const link = cpu.pc + Len;
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}({})", name, abi(rd), as_signed(offset), abi(rs1));
#endif
#ifndef INTERPRETED
  jit.done = true;
  if (jit.enabled) {
    jit.translate_jalr(cpu, rd, rs1, offset, Len);
  }
#endif
  cpu.write_pc_abs(target);
  cpu.write_reg(rd, link);
}

/// No operation
template <reg_t Len = 4>
[[gnu::always_inline]] inline auto nop(CPU &cpu,
                                       [[maybe_unused]] gccjit::GCCJIT &jit,
                                       [[maybe_unused]] char const *name)
    -> void {
#ifdef PRINT_ASM
  trace(cpu, "{}", name);
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    jit.translate_nop(cpu, Len);
  }
#endif
  cpu.write_pc_rel(Len);
}

/**
 * @brief Zicsr: rd = csr, then csr = src (csr_op_rw), csr |= src (csr_op_rs)
 * or csr &= ~src (csr_op_rc). src is a register index, or with csr_op_imm the
 * immediate itself. Set and clear do not write the CSR if src is x0 or 0.
 */
template <reg_t OpBits>
[[gnu::always_inline]] inline auto
zicsr(CPU &cpu, gccjit::GCCJIT &jit, [[maybe_unused]] char const *name,
      reg_t const rd, reg_t const src, reg_t const csr) -> void {
  constexpr reg_t len = 4;
  constexpr auto is_imm = (OpBits & csr_op_imm) != 0;
  constexpr auto kind = OpBits & ~csr_op_imm;
  // fflags, frm and fcsr are views of the same register
  if (is_float_csr(csr)) [[unlikely]] {
    insn_csr_float(cpu, jit, rd, src, csr, OpBits);
    return;
  }
  // vxsat, vxrm and vcsr are views of the same state
  if (is_vector_csr(csr)) [[unlikely]] {
    insn_csr_vector(cpu, jit, rd, src, csr, OpBits);
    return;
  }
  auto const old = cpu.csrs[csr];
  if constexpr (kind == csr_op_rw) {
    cpu.csrs[csr] = is_imm ? src : cpu.read_reg(src);
  } else if (src != 0) {
    auto const value = is_imm ? src : cpu.read_reg(src);
    if constexpr (kind == csr_op_rs) {
      cpu.csrs[csr] |= value;
    } else {
      cpu.csrs[csr] &= ~value;
    }
  }
  cpu.write_reg(rd, old);
#ifdef PRINT_ASM
  if constexpr (is_imm) {
    trace(cpu, "{} {}, {}, {}", name, abi(rd), src, csr_name(csr));
  } else {
    trace(cpu, "{} {}, {}, {}", name, abi(rd), abi(src), csr_name(csr));
  }
#endif
#ifndef INTERPRETED
  if (jit.enabled) {
    if constexpr (OpBits == csr_op_rw) {
      jit.translate_csrrw(cpu, src, csr, rd);
    } else if constexpr (OpBits == csr_op_rs) {
      jit.translate_csrrs(cpu, src, csr, rd);
    } else if constexpr (OpBits == csr_op_rc) {
      jit.translate_csrrc(cpu, src, csr, rd);
    } else if constexpr (OpBits == (csr_op_rw | csr_op_imm)) {
      jit.translate_csrrwi(cpu, src, csr, rd);
    } else if constexpr (OpBits == (csr_op_rs | csr_op_imm)) {
      jit.translate_csrrsi(cpu, src, csr, rd);
    } else {
      jit.translate_csrrci(cpu, src, csr, rd);
    }
  }
#endif
  cpu.write_pc_rel(len);
}

} // namespace shape

// NOLINTEND(cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
