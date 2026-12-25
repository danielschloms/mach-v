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
 * The integer operations and comparisons are described by Op and Cmp
 * (architecture/operations.hpp): eval() executes them, the translator
 * (jit/translator.hpp) receives them as they are.
 */

#pragma once

#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cpu/trap.hpp>
#include <decoder/f_lib.hpp>
#include <decoder/v_lib.hpp>
#include <jit/translator.hpp>
#include <mmu/mmu.hpp>
#include <utility/utility.hpp>
#ifdef PRINT_ASM
#include <format>
#include <utility>
#endif

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

namespace shape {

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

/// Destination of loads into x0. A global, as a local whose address escapes
/// gets the hot load handlers a stack protector.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
inline reg_t discard_register = 0;

// --- Shapes ---

/// rd = rs1 op rs2
template <Op O, reg_t Len = 4>
[[gnu::always_inline]] inline auto
op_rr(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
      reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  static_assert(Len == 4 || !is_mul_div(O), "M has no compressed instructions");
  cpu.write_reg(rd, eval(O, cpu.read_reg(rs1), cpu.read_reg(rs2)));
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}, {}", name, abi(rd), abi(rs1), abi(rs2));
#endif
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_op(cpu, O, rs1, rs2, rd, Len);
    } else {
      jit.translate_nop(cpu, Len);
    }
  }
  cpu.write_pc_rel(Len);
}

/// rd = rs1 op imm
template <Op O, reg_t Len = 4>
[[gnu::always_inline]] inline auto
op_ri(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
      reg_t const rd, reg_t const rs1, reg_t const imm) -> void {
  static_assert(has_imm_form(O), "No immediate form");
  cpu.write_reg(rd, eval(O, cpu.read_reg(rs1), imm));
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}, {}", name, abi(rd), abi(rs1), as_signed(imm));
#endif
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_op_imm(cpu, O, rs1, imm, rd, Len);
    } else {
      jit.translate_nop(cpu, Len);
    }
  }
  cpu.write_pc_rel(Len);
}

/// rd = rs1 cmp rs2 ? 1 : 0
template <Cmp C>
[[gnu::always_inline]] inline auto
set_rr(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
       reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  constexpr reg_t len = 4;
  cpu.write_reg(rd, eval(C, cpu.read_reg(rs1), cpu.read_reg(rs2)) ? 1 : 0);
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}, {}", name, abi(rd), abi(rs1), abi(rs2));
#endif
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_set(cpu, C, rs1, rs2, rd, len);
    } else {
      jit.translate_nop(cpu, len);
    }
  }
  cpu.write_pc_rel(len);
}

/// rd = rs1 cmp imm ? 1 : 0
template <Cmp C>
[[gnu::always_inline]] inline auto
set_ri(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
       reg_t const rd, reg_t const rs1, reg_t const imm) -> void {
  constexpr reg_t len = 4;
  cpu.write_reg(rd, eval(C, cpu.read_reg(rs1), imm) ? 1 : 0);
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}, {}", name, abi(rd), abi(rs1), as_signed(imm));
#endif
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_set_imm(cpu, C, rs1, imm, rd, len);
    } else {
      jit.translate_nop(cpu, len);
    }
  }
  cpu.write_pc_rel(len);
}

/// rd = value (a constant at translation time), traced as name rd, imm
template <reg_t Len = 4>
[[gnu::always_inline]] inline auto
assign(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
       reg_t const rd, reg_t const value, [[maybe_unused]] reg_t const imm)
    -> void {
  cpu.write_reg(rd, value);
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}", name, abi(rd), as_signed(imm));
#endif
  if (jit.enabled) {
    if (rd != zero) {
      jit.translate_assign(cpu, rd, value, Len);
    } else {
      jit.translate_nop(cpu, Len);
    }
  }
  cpu.write_pc_rel(Len);
}

/// rd = memory[rs1 + offset], Bytes wide, sign or zero extended
template <unsigned Bytes, bool Signed, reg_t Len = 4>
[[gnu::always_inline]] inline auto
load(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
     reg_t const rd, reg_t const rs1, reg_t const offset) -> void {
  auto const address = cpu.read_reg(rs1) + offset;
  auto const success = MMU::load<Bytes, Signed>(
      address, rd != zero ? cpu.reg_ptr(rd) : &discard_register);
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}({})", name, abi(rd), as_signed(offset), abi(rs1));
#endif
  if (!success) [[unlikely]] {
    // Not translated: the block ends here, the trap handler is not part of it
    jit.end_block();
    take_load_access_fault(cpu);
    return;
  }
  if (jit.enabled) {
    jit.translate_load(cpu, rd, rs1, offset, Bytes, Len, Signed,
                       MMU::is_direct_read(address, Bytes));
  }
  cpu.write_pc_rel(Len);
}

/// memory[rs1 + offset] = rs2, Bytes wide
template <unsigned Bytes, reg_t Len = 4>
[[gnu::always_inline]] inline auto
store(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
      reg_t const rs2, reg_t const rs1, reg_t const offset) -> void {
  auto const address = cpu.read_reg(rs1) + offset;
  auto const success = MMU::store<Bytes>(address, cpu.reg_ptr(rs2));
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}({})", name, abi(rs2), as_signed(offset), abi(rs1));
#endif
  if (!success) [[unlikely]] {
    // Not translated: the block ends here, the trap handler is not part of it
    jit.end_block();
    take_store_access_fault(cpu);
    return;
  }
  if (jit.enabled) {
    jit.translate_store(cpu, rs2, rs1, offset, Bytes, Len,
                        MMU::is_direct_write(address, Bytes));
  }
  cpu.write_pc_rel(Len);
}

/// if (rs1 cmp rs2) pc += offset
template <Cmp C, reg_t Len = 4>
[[gnu::always_inline]] inline auto
branch(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
       reg_t const rs1, reg_t const rs2, reg_t const offset) -> void {
  auto const taken = eval(C, cpu.read_reg(rs1), cpu.read_reg(rs2));
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {} <0x{:x}>", name, abi(rs1), abi(rs2), cpu.pc + offset);
#endif
  if (jit.enabled) {
    jit.translate_branch(cpu, C, rs1, rs2, offset, Len, taken);
  }
  cpu.write_pc_rel(taken ? offset : Len);
}

/// rd = pc + Len, pc += offset
template <reg_t Len = 4>
[[gnu::always_inline]] inline auto jal(CPU &cpu, Translator &jit,
                                       [[maybe_unused]] char const *name,
                                       reg_t const rd, reg_t const offset)
    -> void {
#ifdef PRINT_ASM
  trace(cpu, "{} {}, <0x{:08x}> (PC + {})", name, abi(rd), cpu.pc + offset,
        as_signed(offset));
#endif
  if (jit.enabled) {
    // When using a PC target map, we don't need to stop block creation on PC
    // relative jumps. Jumping into an already compiled block will simply cause
    // a valid direct chain. The only "downside" would be simple infinite loops
    // where we never break out of JIT execution, which are rarely useful
    jit.translate_jal(cpu, rd, offset, Len);
  }
  cpu.write_reg(rd, cpu.pc + Len);
  cpu.write_pc_rel(offset);
}

/// rd = pc + Len, pc = (rs1 + offset) & ~1. Ends the JIT block.
template <reg_t Len = 4>
[[gnu::always_inline]] inline auto
jalr(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
     reg_t const rd, reg_t const rs1, reg_t const offset) -> void {
  // The target is read before rd is written, as rd may be rs1
  auto const target = (cpu.read_reg(rs1) + offset) & ~reg_t{1};
  auto const link = cpu.pc + Len;
#ifdef PRINT_ASM
  trace(cpu, "{} {}, {}({})", name, abi(rd), as_signed(offset), abi(rs1));
#endif
  jit.end_block();
  if (jit.enabled) {
    jit.translate_jalr(cpu, rd, rs1, offset, Len);
  }
  cpu.write_pc_abs(target);
  cpu.write_reg(rd, link);
}

/// No operation
template <reg_t Len = 4>
[[gnu::always_inline]] inline auto nop(CPU &cpu, Translator &jit,
                                       [[maybe_unused]] char const *name)
    -> void {
#ifdef PRINT_ASM
  trace(cpu, "{}", name);
#endif
  if (jit.enabled) {
    jit.translate_nop(cpu, Len);
  }
  cpu.write_pc_rel(Len);
}

/**
 * @brief Zicsr: rd = csr, then csr = src (csr_op_rw), csr |= src (csr_op_rs)
 * or csr &= ~src (csr_op_rc). src is a register index, or with csr_op_imm the
 * immediate itself. Set and clear do not write the CSR if src is x0 or 0.
 * Writes to read-only CSRs are ignored. TODO(T5.2): illegal instruction trap
 */
template <reg_t OpBits>
[[gnu::always_inline]] inline auto
zicsr(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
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
    if (!is_read_only_csr(csr)) [[likely]] {
      cpu.csrs[csr] = is_imm ? src : cpu.read_reg(src);
    }
  } else if (src != 0 && !is_read_only_csr(csr)) {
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
  if (jit.enabled) {
    jit.translate_csr(cpu, OpBits, src, csr, rd);
  }
  cpu.write_pc_rel(len);
}

} // namespace shape

// NOLINTEND(cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
