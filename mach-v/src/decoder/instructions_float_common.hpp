/**
 * @file
 * @author Daniel Schloms
 * @brief Helpers shared by the F and D extensions: rounding modes, exception
 * flags, execution and translation (exec_f()), and the PRINT_ASM trace.
 */

#pragma once

extern "C" {
#include "softfloat.h"
}
#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <jit/guest_registers.hpp>
#include <jit/translator.hpp>
#include <type_traits>
#ifdef PRINT_ASM
#include <array>
#include <format>
#include <string>
#endif

namespace fpu {

inline constexpr reg_t pc_increment = 4;   ///< Of 32-bit instructions
inline constexpr reg_t c_pc_increment = 2; ///< Of compressed instructions

/// @name fcsr layout
/// fflags in bits 0-4, frm in bits 5-7. fflags and frm are views of fcsr, so
/// only csrs[fcsr] holds state.
///@{
inline constexpr reg_t fflags_mask = 0x1fU;
inline constexpr reg_t frm_shift = 5;
inline constexpr reg_t frm_mask = 0x7U;
///@}

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
/// The dynamic rounding mode (frm)
inline auto read_frm(CPU const *cpu) -> reg_t {
  return (cpu->csrs[fcsr] >> frm_shift) & frm_mask;
}

/// The softfloat rounding mode of instruction field @a rm (dyn: frm). The
/// RISC-V encodings of RNE-RMM are the softfloat ones.
inline auto to_softfloat_rm(CPU const *cpu, reg_t const rm) -> uint_fast8_t {
  auto const resolved = rm == rm_dyn ? read_frm(cpu) : rm;
  if (resolved > rm_rmm) [[unlikely]] {
    // Reserved, should raise an illegal instruction exception
    // TODO: error handling
    return softfloat_round_near_even;
  }
  return static_cast<uint_fast8_t>(resolved);
}

/// Set the softfloat rounding mode for instruction field @a rm
inline auto set_rounding_mode(CPU const *cpu, reg_t const rm) -> void {
  softfloat_roundingMode = to_softfloat_rm(cpu, rm);
}

/// Accrue the softfloat exception flags (same layout) into fflags
inline auto accrue_flags(CPU *cpu) -> void {
  cpu->csrs[fcsr] |= softfloat_exceptionFlags & fflags_mask;
  softfloat_exceptionFlags = 0;
}
// NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

/// The value of an operand: of f register @a reg
template <typename T> auto read_operand(CPU &cpu, FReg const reg) -> T {
  if constexpr (std::is_same_v<T, float32_t>) {
    return cpu.read_freg_f32(reg.n);
  } else {
    return cpu.read_freg_f64(reg.n);
  }
}
/// Of x register @a reg
template <typename T> auto read_operand(CPU &cpu, XReg const reg) -> T {
  return cpu.read_reg(reg.n);
}
/// An immediate
template <typename T> auto read_operand(CPU & /*cpu*/, reg_t const value) -> T {
  return value;
}

/// Write a result to its register
inline auto write_result(CPU &cpu, FReg const reg, float32_t const value)
    -> void {
  cpu.write_freg_f32(reg.n, value);
}
/// Write a result to its register
inline auto write_result(CPU &cpu, FReg const reg, float64_t const value)
    -> void {
  cpu.write_freg_f64(reg.n, value);
}
/// Write a result to its register
inline auto write_result(CPU &cpu, XReg const reg, reg_t const value) -> void {
  cpu.write_reg(reg.n, value);
}

/// reg_t, for any T
template <typename T> struct AsNumber {
  using Type = reg_t;
};

/// F, which takes and returns values, as a function of the operands of the
/// instruction. Each is an FReg, an XReg, or an immediate (reg_t).
template <auto F, typename Signature, typename Rd, typename... Operands>
struct OnRegisters;
template <auto F, typename Result, typename... Values, typename Rd,
          typename... Operands>
struct OnRegisters<F, Result (*)(CPU *, Values...), Rd, Operands...> {
  static auto call(CPU *cpu, reg_t const rd,
                   typename AsNumber<Operands>::Type const... operands)
      -> void {
    write_result(*cpu, Rd{rd},
                 F(cpu, read_operand<Values>(*cpu, Operands{operands})...));
  }
};

/// The number of a register, or the value of an immediate
inline auto number(FReg const reg) -> reg_t { return reg.n; }
/// The number of a register, or the value of an immediate
inline auto number(XReg const reg) -> reg_t { return reg.n; }
/// The number of a register, or the value of an immediate
inline auto number(reg_t const value) -> reg_t { return value; }

/// rd = F(&cpu, operands...): execute it, translate it to a call (if
/// recording) and advance the PC. F takes and returns values, and only uses the
/// CPU for fcsr.
template <auto F, typename Rd, typename... Operands>
[[gnu::always_inline]] inline auto
exec_f(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
       Rd const rd, Operands const... operands) -> void {
  constexpr auto call = &OnRegisters<F, decltype(F), Rd, Operands...>::call;
  call(&cpu, number(rd), number(operands)...);
  if (jit.enabled) {
    jit.translate_call<call>(cpu, name, pc_increment,
                             (writes(rd) | ... | reads(operands)), number(rd),
                             number(operands)...);
  }
  cpu.write_pc_rel(pc_increment);
}

/// Load or store Bytes at rs1 + @a offset with Access, and translate it. Access
/// takes the f register and the address.
template <FpAccess Access, unsigned Bytes, reg_t Increment = pc_increment>
[[gnu::always_inline]] inline auto load_fp(CPU &cpu, Translator &jit,
                                           reg_t const rd, reg_t const rs1,
                                           reg_t const offset) -> void {
  Access(&cpu, rd, cpu.read_reg(rs1) + offset);
  if (jit.enabled) {
    jit.translate_fp_load(cpu, rd, rs1, offset, Bytes, Increment, Access);
  }
  cpu.write_pc_rel(Increment);
}

/// See load_fp()
template <FpAccess Access, unsigned Bytes, reg_t Increment = pc_increment>
[[gnu::always_inline]] inline auto store_fp(CPU &cpu, Translator &jit,
                                            reg_t const rs2, reg_t const rs1,
                                            reg_t const offset) -> void {
  Access(&cpu, rs2, cpu.read_reg(rs1) + offset);
  if (jit.enabled) {
    jit.translate_fp_store(cpu, rs2, rs1, offset, Bytes, Increment, Access);
  }
  cpu.write_pc_rel(Increment);
}

/// Execute the sign operation Operation on values of Bytes with F, and
/// translate it
template <auto F, SignOp Operation, unsigned Bytes>
[[gnu::always_inline]] inline auto sign_fp(CPU &cpu, Translator &jit,
                                           reg_t const rd, reg_t const rs1,
                                           reg_t const rs2) -> void {
  using Value = decltype(F({}, {}));
  write_result(cpu, FReg{rd},
               F(read_operand<Value>(cpu, FReg{rs1}),
                 read_operand<Value>(cpu, FReg{rs2})));
  if (jit.enabled) {
    jit.translate_fp_sign(cpu, Operation, rd, rs1, rs2, Bytes, pc_increment);
  }
  cpu.write_pc_rel(pc_increment);
}

#ifdef PRINT_ASM
inline constexpr auto rm_names = std::to_array<char const *>(
    {"rne", "rtz", "rdn", "rup", "rmm", "", "", ""});

inline auto f_name(reg_t const reg) -> std::string {
  return std::format("f{}", reg);
}

inline auto rm_suffix(reg_t const rm) -> std::string {
  return rm == rm_dyn ? std::string{} : std::format(", {}", rm_names.at(rm));
}

inline auto asm_r(CPU &cpu, char const *mnemonic, std::string const &rd,
                  std::string const &rs1, std::string const &rs2 = {},
                  std::string const &suffix = {}) -> void {
  cpu.asm_string += std::format("    {} {}, {}", mnemonic, rd, rs1);
  if (!rs2.empty()) {
    cpu.asm_string += std::format(", {}", rs2);
  }
  cpu.asm_string += suffix;
}

inline auto asm_r4(CPU &cpu, char const *mnemonic, reg_t const rd,
                   reg_t const rs1, reg_t const rs2, reg_t const rs3,
                   reg_t const rm) -> void {
  cpu.asm_string +=
      std::format("    {} {}, {}, {}, {}{}", mnemonic, f_name(rd), f_name(rs1),
                  f_name(rs2), f_name(rs3), rm_suffix(rm));
}

/// Trace of loads and stores: mnemonic freg, offset(xreg)
inline auto asm_mem(CPU &cpu, char const *mnemonic, reg_t const freg,
                    signed_reg_t const offset, char const *base) -> void {
  cpu.asm_string +=
      std::format("    {} {}, {}({})", mnemonic, f_name(freg), offset, base);
}
#endif

} // namespace fpu
