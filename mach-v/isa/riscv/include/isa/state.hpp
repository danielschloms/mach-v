/**
 * @file
 * @author Daniel Schloms
 * @brief The architectural state of a RISC-V hart, except for the PC. Every ISA
 * has this header with a type isa::State.
 */

#pragma once

#include "softfloat_types.h"
#include <architecture/csr.hpp>
#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <machine/config.hpp>
#include <string>

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic,
// cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

/// VLEN in bits (machine::vlen), also used unqualified by the V extension
inline constexpr unsigned vlen = machine::vlen;

constexpr auto n_registers = 32; ///< Integer and floating-point registers
constexpr auto n_csrs = 4096;    ///< The CSR address space
constexpr auto n_vector_registers = 32; ///< Vector registers
/// Bytes of all vector registers together
constexpr auto n_vector_field_bytes = (vlen >> 3) * n_vector_registers;

using RegisterFile = std::array<reg_t, n_registers>;       ///< x0-x31
using FloatRegisterFile = std::array<freg_t, n_registers>; ///< f0-f31
using CSRFile = std::array<reg_t, n_csrs>; ///< All CSRs, by number
/// v0-v31, contiguous (the layout softvector expects)
using VectorField = std::array<uint8_t, n_vector_field_bytes>;

/// The value of misa: XLEN and the extensions, one bit per letter
constexpr auto misa_value() -> reg_t {
  constexpr auto bit = [](char const extension) -> reg_t {
    return reg_t{1} << static_cast<unsigned>(extension - 'A');
  };
  constexpr auto mxl = reg_t{machine::xlen == 64 ? 2 : 1};
  // Below 128 bits, only the smaller Zve* extensions are supported
  constexpr auto v = vlen >= 128 ? bit('V') : reg_t{0};
  return (mxl << (machine::xlen - 2)) | bit('A') | bit('C') | bit('D') |
         bit('F') | bit('I') | bit('M') | v;
}

namespace isa {

/// The CSRs after a reset
inline auto initial_csrs() -> CSRFile {
  auto csrs = CSRFile{};
  csrs[misa] = misa_value();
  csrs[mstatus] = mstatus_mpp_m;
  csrs[vlenb] = vlen / 8;
  // Until the first vsetvl, vtype is illegal
  csrs[vtype] = reg_t{1} << (machine::xlen - 1);
  return csrs;
}

/// The registers, CSRs and the LR/SC reservation. The PC and the number of
/// executed instructions are in the CPU, because every ISA has them.
struct State {
  RegisterFile registers{};              ///< x0-x31
  FloatRegisterFile f_registers{};       ///< f0-f31
  alignas(64) VectorField v_registers{}; ///< v0-v31, each VLEN bits

  /// @name LR/SC reservation (A extension)
  /// The address of the last lr, until the next sc.
  ///@{
  bool reservation_valid = false;
  reg_t reservation_address = 0;
  ///@}

  /// @name Counter CSRs
  /// minstret and mcycle are the instruction count plus these offsets, which
  /// change when a program writes them.
  ///@{
  uint64_t instret_offset = 0;
  uint64_t cycle_offset = 0;
  ///@}

  CSRFile csrs = initial_csrs(); ///< All CSRs, by number

#ifdef PRINT_ASM
  /// @name Register accesses of the current instruction, for the trace
  ///@{
  std::string reads;
  std::string writes;
  ///@}
#endif

  /// @name Register access
  /// Writes to x0 are discarded, except by write_reg_nonzero(), which must
  /// only be used if reg is not x0. With FLEN 64, single-precision values are
  /// NaN-boxed: f32 reads of a register that is not NaN-boxed return the
  /// canonical NaN.
  ///@{
  auto reg_ptr(unsigned const reg) -> reg_t * { return registers.data() + reg; }

  auto freg_ptr(unsigned const reg) -> freg_t * {
    return f_registers.data() + reg;
  }

#ifdef PRINT_RW
  /// Add a read of @a reg to the trace. Without x0, which is a constant.
  auto trace_read(unsigned const reg) -> void {
    if (reg != zero) {
      reads += std::format("Read {} -> [ 0x{:x} | {} | {} ]\n",
                           abi_name_table[reg], registers[reg], registers[reg],
                           static_cast<signed_reg_t>(registers[reg]));
    }
  }

  /// Add a write of @a reg, which has its new value, to the trace
  auto trace_write(unsigned const reg) -> void {
    if (reg != zero) {
      writes += std::format("Write {} <- [ 0x{:x} | {} | {} ]\n",
                            abi_name_table[reg], registers[reg], registers[reg],
                            static_cast<signed_reg_t>(registers[reg]));
    }
  }
#endif

  auto read_reg(unsigned const reg) -> reg_t {
#ifdef PRINT_RW
    trace_read(reg);
#endif
    return registers[reg];
  }

  auto read_freg_f32(unsigned const reg) -> float32_t {
#if MACHV_FLEN == 64
    auto const value = f_registers[reg];
    return float32_t{(value & f32_box) == f32_box ? static_cast<uint32_t>(value)
                                                  : f32_canonical_nan};
#else
    return float32_t{f_registers[reg]};
#endif
  }

#if MACHV_FLEN == 64
  auto read_freg_f64(unsigned const reg) -> float64_t {
    return float64_t{f_registers[reg]};
  }
#endif

  auto read_reg_signed(unsigned const reg) -> signed_reg_t {
#ifdef PRINT_RW
    trace_read(reg);
#endif
    return static_cast<signed_reg_t>(registers[reg]);
  }

  auto write_reg(unsigned const reg, reg_t const value) -> void {
    if (reg != zero) {
      registers[reg] = value;
#ifdef PRINT_RW
      trace_write(reg);
#endif
    }
  }

  auto write_reg_nonzero(unsigned const reg, reg_t const value) -> void {
    registers[reg] = value;
#ifdef PRINT_RW
    trace_write(reg);
#endif
  }

  auto write_sreg_i32(unsigned const reg, int32_t value) -> void {
    if (reg != zero) {
      registers[reg] = static_cast<signed_reg_t>(value);
#ifdef PRINT_RW
      trace_write(reg);
#endif
    }
  }

  auto write_freg_f32(unsigned const reg, float32_t const value) -> void {
#if MACHV_FLEN == 64
    f_registers[reg] = f32_box | value.v;
#else
    f_registers[reg] = value.v;
#endif
  }

#if MACHV_FLEN == 64
  auto write_freg_f64(unsigned const reg, float64_t const value) -> void {
    f_registers[reg] = value.v;
  }
#endif

  ///@}
};

/// Whether one of the @a states an instruction needs (mstatus_fs_mask,
/// mstatus_vs_mask or both) is off, which makes it illegal. A state is either
/// off (0) or dirty (all bits set, see legal_mstatus()), so for one of them it
/// is enough if any bit is set, which the host tests in one instruction.
[[gnu::always_inline]] inline auto is_state_off(State const &state,
                                                reg_t const states) -> bool {
  auto const is_single = states == mstatus_fs_mask || states == mstatus_vs_mask;
  auto const active = state.csrs[mstatus] & states;
  return is_single ? active == 0 : active != states;
}

} // namespace isa

// NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic,
// cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
