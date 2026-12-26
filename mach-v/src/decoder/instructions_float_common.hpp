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
#include <cpu/trap.hpp>
#include <cstdint>
#include <jit/guest_registers.hpp>
#include <jit/translator.hpp>
#include <mmu/mmu.hpp>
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

/// Whether frm is reserved. Instructions that use it are illegal then.
inline auto is_frm_reserved(CPU const *cpu) -> bool {
  return read_frm(cpu) > rm_rmm;
}

/// The softfloat rounding mode of instruction field @a rm (dyn: frm). The
/// RISC-V encodings of RNE-RMM are the softfloat ones. Reserved ones do not get
/// here: the decoder rejects those of rm, exec_rounded() those of frm.
inline auto to_softfloat_rm(CPU const *cpu, reg_t const rm) -> uint_fast8_t {
  return static_cast<uint_fast8_t>(rm == rm_dyn ? read_frm(cpu) : rm);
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

/// Compiled code passes the contents of f registers as double, whatever they
/// are, so that they stay in the FP registers of the host. Values of x
/// registers and immediates are passed as they are.
template <typename T>
using Passed = std::conditional_t<
    std::is_same_v<T, float32_t> || std::is_same_v<T, float64_t>, double, T>;

/// Whether an operand is a T: single-precision values are NaN-boxed
template <typename T> auto is_value(Passed<T> const contents) -> bool {
  if constexpr (std::is_same_v<T, float32_t>) {
    return std::bit_cast<freg_t>(contents) >= f32_box;
  } else {
    return true;
  }
}

/// The value of an operand that is a T (is_value())
template <typename T> auto unpack(Passed<T> const contents) -> T {
  if constexpr (std::is_same_v<T, float32_t>) {
    return float32_t{static_cast<uint32_t>(std::bit_cast<freg_t>(contents))};
  } else {
    return std::bit_cast<T>(contents);
  }
}

/// The value of any operand: the canonical NaN if it is not NaN-boxed
template <typename T> auto unpack_any(Passed<T> const contents) -> T {
  if constexpr (std::is_same_v<T, float32_t>) {
    if (!is_value<T>(contents)) {
      return float32_t{f32_canonical_nan};
    }
  }
  return unpack<T>(contents);
}

/// The contents of the register for a result
template <typename T> auto pack(T const value) -> Passed<T> {
  if constexpr (!std::is_same_v<T, float32_t>) {
    return std::bit_cast<Passed<T>>(value);
  } else if constexpr (std::endian::native == std::endian::little) {
    // In a vector, i.e. without leaving the FP registers of the host
    using Floats [[gnu::vector_size(16)]] = float;
    using Doubles [[gnu::vector_size(16)]] = double;
    auto const box =
        std::bit_cast<float>(static_cast<uint32_t>(f32_box >> 32U));
    return std::bit_cast<Doubles>(
        Floats{std::bit_cast<float>(value.v), box, 0, 0})[0];
  } else {
    return std::bit_cast<double>(f32_box | value.v);
  }
}

/// F, as compiled code calls it
template <auto F, typename Signature = decltype(F)> struct Compiled;
template <auto F, typename Result, typename... Values>
struct Compiled<F, Result (*)(CPU *, Values...)> {
  static auto call(CPU *cpu, Passed<Values>... operands) -> Passed<Result> {
    // A branch, so that the result does not depend on the check (in the CPU
    // pipeline)
    if ((is_value<Values>(operands) && ...)) [[likely]] {
      return pack<Result>(F(cpu, unpack<Values>(operands)...));
    }
    return call_any(cpu, operands...);
  }

private:
  [[gnu::cold, gnu::noinline]] static auto call_any(CPU *cpu,
                                                    Passed<Values>... operands)
      -> Passed<Result> {
    return pack<Result>(F(cpu, unpack_any<Values>(operands)...));
  }
};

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

/// rd = F(&cpu, operands...)
template <auto F, typename Rd, typename... Operands>
[[gnu::always_inline]] inline auto execute(CPU &cpu, Rd const rd,
                                           Operands const... operands) -> void {
  [&]<typename Result, typename... Values>(
      Result (*)(CPU *, Values...)) -> void {
    write_result(cpu, rd, F(&cpu, read_operand<Values>(cpu, operands)...));
  }(F);
}

/// rd = F(&cpu, operands...): execute it, translate it to a call (if
/// recording) and advance the PC. F takes and returns values, and only uses the
/// CPU for fcsr. An operand is an FReg or an XReg.
template <auto F, typename Rd, typename... Operands>
[[gnu::always_inline]] inline auto
exec_f(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
       Rd const rd, Operands const... operands) -> void {
  execute<F>(cpu, rd, operands...);
  if (jit.enabled) {
    jit.translate_value_call<&Compiled<F>::call>(cpu, name, pc_increment, rd,
                                                 operands...);
  }
  cpu.write_pc_rel(pc_increment);
}

/// exec_f() for an instruction with a rounding mode, the last operand of F
template <auto F, typename Rd, typename... Operands>
[[gnu::always_inline]] inline auto
exec_rounded(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
             reg_t const rm, Rd const rd, Operands const... operands) -> void {
  auto const mode = rm == rm_dyn ? read_frm(&cpu) : rm;
  if (mode > rm_rmm) [[unlikely]] {
    // Reserved, only possible in frm (the decoder rejects a reserved rm). Not
    // translated: the block ends here, the trap handler is not part of it.
    jit.end_block();
    take_illegal_instruction(cpu);
    return;
  }
  execute<F>(cpu, rd, operands..., mode);
  if (jit.enabled) {
    if (rm == rm_dyn) {
      jit.require_legal_frm();
    }
    jit.translate_value_call<&Compiled<F>::call>(cpu, name, pc_increment, rd,
                                                 operands..., rm);
  }
  cpu.write_pc_rel(pc_increment);
}

/// Load or store Bytes at rs1 + @a offset with Access, and translate it. Access
/// takes the f register and the address.
template <FpAccess Access, unsigned Bytes, reg_t Increment = pc_increment>
[[gnu::always_inline]] inline auto load_fp(CPU &cpu, Translator &jit,
                                           reg_t const rd, reg_t const rs1,
                                           reg_t const offset) -> void {
  auto const address = cpu.read_reg(rs1) + offset;
  if (!Access(&cpu, rd, address)) [[unlikely]] {
    // Not translated: the block ends here, the trap handler is not part of it
    jit.end_block();
    take_load_access_fault(cpu);
    return;
  }
  if (jit.enabled) {
    jit.translate_fp_load(cpu, rd, rs1, offset, Bytes, Increment, Access,
                          MMU::is_direct_read(address, Bytes));
  }
  cpu.write_pc_rel(Increment);
}

/// See load_fp()
template <FpAccess Access, unsigned Bytes, reg_t Increment = pc_increment>
[[gnu::always_inline]] inline auto store_fp(CPU &cpu, Translator &jit,
                                            reg_t const rs2, reg_t const rs1,
                                            reg_t const offset) -> void {
  auto const address = cpu.read_reg(rs1) + offset;
  if (!Access(&cpu, rs2, address)) [[unlikely]] {
    // Not translated: the block ends here, the trap handler is not part of it
    jit.end_block();
    take_store_access_fault(cpu);
    return;
  }
  if (jit.enabled) {
    jit.translate_fp_store(cpu, rs2, rs1, offset, Bytes, Increment, Access,
                           MMU::is_direct_write(address, Bytes));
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
