/**
 * @file
 * @author Daniel Schloms
 * @brief Reading and writing CSRs as the Zicsr instructions see them.
 *
 * Most CSRs are plain: a Zicsr instruction accesses isa::State::csrs directly.
 * The others are views of the state of another CSR, do not take every value, or
 * are counters.
 */

#pragma once

#include <architecture/csr.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <machine/clock.hpp>

/// Whether Zicsr instructions access isa::State::csrs[number] without any
/// conversion. Compiled code does so inline, and calls csr_read() and
/// csr_write() for the other CSRs.
constexpr auto is_plain_csr(reg_t const number) -> bool {
  switch (number) {
  case fflags:
  case frm:
  case fcsr:
  case vxsat:
  case vxrm:
  case vcsr:
  case misa:
  case mstatus:
  case mepc:
  case time_csr:
  case timeh:
    return false;
  default:
    return !is_zero_csr(number) && !is_counter_csr(number);
  }
}

/// How the interpreter accesses a CSR
enum class CsrKind : uint8_t {
  missing, ///< Illegal
  plain,   ///< Directly, see is_plain_csr()
  special, ///< With one of the cases of csr_read() and csr_write()
};

/// The kind of all CSR numbers
consteval auto find_csr_kinds() -> std::array<CsrKind, n_csrs> {
  auto kinds = std::array<CsrKind, n_csrs>{};
  for (reg_t number = 0; number < n_csrs; number++) {
    if (csr_exists(number)) {
      kinds.at(number) =
          is_plain_csr(number) ? CsrKind::plain : CsrKind::special;
    }
  }
  return kinds;
}

/// A lookup is faster than csr_exists() and is_plain_csr()
inline constexpr auto csr_kinds = find_csr_kinds();

/// csr_state() of all CSR numbers (the masks fit into 16 bits)
consteval auto find_csr_states() -> std::array<uint16_t, n_csrs> {
  auto states = std::array<uint16_t, n_csrs>{};
  for (reg_t number = 0; number < n_csrs; number++) {
    states.at(number) = static_cast<uint16_t>(csr_state(number));
  }
  return states;
}
inline constexpr auto csr_states = find_csr_states();

/// The value of mstatus after @a value was written. Machine mode is the only
/// privilege level, so MPP always holds it, and the fields for the others
/// (e.g. MPRV, SPP) are 0. Writes to the f and v registers are not tracked, so
/// FS and VS are either off or dirty: initial and clean become dirty, which the
/// specification allows. SD follows from them.
constexpr auto legal_mstatus(reg_t const value) -> reg_t {
  constexpr auto writable = mstatus_mie_mask | mstatus_mpie_mask;
  auto const fs = (value & mstatus_fs_mask) != 0 ? mstatus_fs_mask : reg_t{0};
  auto const vs = (value & mstatus_vs_mask) != 0 ? mstatus_vs_mask : reg_t{0};
  auto const sd = (fs | vs) != 0 ? mstatus_sd_mask : reg_t{0};
  return (value & writable) | mstatus_mpp_m | fs | vs | sd;
}

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

/// The value of a counter for the current instruction: the instructions before
/// it, although it is counted itself already. There is no notion of time, so
/// every instruction takes one cycle.
inline auto read_counter(CPU const &cpu, uint64_t const offset) -> uint64_t {
  return cpu.instruction_count - 1 + offset;
}

/// Set a counter, so that the next instruction reads @a value: the writing
/// instruction does not increment it
inline auto write_counter(CPU const &cpu, uint64_t &offset,
                          uint64_t const value) -> void {
  offset = value - cpu.instruction_count;
}

/// @a counter with @a value in the lower XLEN bits
constexpr auto with_low_half(uint64_t const counter, reg_t const value)
    -> uint64_t {
  return (counter & ~uint64_t{~reg_t{0}}) | value;
}

/// @a counter with @a value in the upper 32 bits
constexpr auto with_high_half(uint64_t const counter, reg_t const value)
    -> uint64_t {
  return (uint64_t{value} << 32U) | static_cast<uint32_t>(counter);
}

/// Whether an access is legal: the CSR exists, the state it belongs to is not
/// off, and it is not a read-only one if the access writes
inline auto is_legal_csr_access(CPU const &cpu, reg_t const number,
                                bool const writes) -> bool {
  auto const state = csr_states[number];
  return csr_kinds[number] != CsrKind::missing &&
         (cpu.state.csrs[mstatus] & state) == state &&
         !(writes && is_read_only_csr(number));
}

/// The value of a CSR
inline auto csr_read(CPU const &cpu, reg_t const number) -> reg_t {
  auto const &csrs = cpu.state.csrs;
  if (csr_kinds[number] == CsrKind::plain) [[likely]] {
    return csrs[number];
  }
  switch (number) {
  // fcsr holds the state, fflags and frm are views of it
  case fflags:
    return csrs[fcsr] & fflags_mask;
  case frm:
    return (csrs[fcsr] >> frm_shift) & frm_mask;
  // vxsat and vxrm hold the state, vcsr is a view of both
  case vcsr:
    return (csrs[vxrm] << vcsr_vxrm_shift) | csrs[vxsat];
  case cycle:
  case mcycle:
    return static_cast<reg_t>(read_counter(cpu, cpu.state.cycle_offset));
  case instret:
  case minstret:
    return static_cast<reg_t>(read_counter(cpu, cpu.state.instret_offset));
  case time_csr:
    return static_cast<reg_t>(machine::read_clock());
  // The upper halves, RV32 only
  case timeh:
    return static_cast<reg_t>(machine::read_clock() >> 32U);
  case cycleh:
  case mcycleh:
    return static_cast<reg_t>(read_counter(cpu, cpu.state.cycle_offset) >> 32U);
  case instreth:
  case minstreth:
    return static_cast<reg_t>(read_counter(cpu, cpu.state.instret_offset) >>
                              32U);
  default:
    return csrs[number];
  }
}

/// Write a CSR, which must not be a read-only one
inline auto csr_write(CPU &cpu, reg_t const number, reg_t const value) -> void {
  auto &csrs = cpu.state.csrs;
  if (csr_kinds[number] == CsrKind::plain) [[likely]] {
    csrs[number] = value;
    return;
  }
  switch (number) {
  case fflags:
    csrs[fcsr] = (csrs[fcsr] & ~fflags_mask) | (value & fflags_mask);
    break;
  case frm:
    csrs[fcsr] = (csrs[fcsr] & fflags_mask) | ((value & frm_mask) << frm_shift);
    break;
  case fcsr:
    csrs[fcsr] = value & fcsr_mask;
    break;
  case vxsat:
    csrs[vxsat] = value & vxsat_mask;
    break;
  case vxrm:
    csrs[vxrm] = value & vxrm_mask;
    break;
  case vcsr:
    csrs[vxsat] = value & vxsat_mask;
    csrs[vxrm] = (value >> vcsr_vxrm_shift) & vxrm_mask;
    break;
  case mcycle:
    write_counter(
        cpu, cpu.state.cycle_offset,
        with_low_half(read_counter(cpu, cpu.state.cycle_offset), value));
    break;
  case minstret:
    write_counter(
        cpu, cpu.state.instret_offset,
        with_low_half(read_counter(cpu, cpu.state.instret_offset), value));
    break;
  case mcycleh:
    write_counter(
        cpu, cpu.state.cycle_offset,
        with_high_half(read_counter(cpu, cpu.state.cycle_offset), value));
    break;
  case minstreth:
    write_counter(
        cpu, cpu.state.instret_offset,
        with_high_half(read_counter(cpu, cpu.state.instret_offset), value));
    break;
  case mstatus:
    csrs[mstatus] = legal_mstatus(value);
    break;
  case mepc:
    // Bit 0 is always 0, as no instruction starts at an odd address
    csrs[mepc] = value & ~reg_t{1};
    break;
  default:
    // No effect: misa (extensions can not be turned off) and is_zero_csr()
    break;
  }
}

// NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
