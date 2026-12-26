/**
 * @file
 * @author Daniel Schloms
 * @brief Reading and writing CSRs as the Zicsr instructions see them.
 *
 * Most CSRs are plain: a Zicsr instruction accesses CPU::csrs directly. The
 * others are views of the state of another CSR, or do not take every value.
 */

#pragma once

#include <architecture/csr.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>

/// Whether Zicsr instructions access CPU::csrs[number] without any conversion.
/// Compiled code does so inline, and calls csr_read() and csr_write() for the
/// other CSRs.
constexpr auto is_plain_csr(reg_t const number) -> bool {
  switch (number) {
  case fflags:
  case frm:
  case fcsr:
  case vxsat:
  case vxrm:
  case vcsr:
  case misa:
    return false;
  default:
    return true;
  }
}

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

/// The value of a CSR
inline auto csr_read(CPU const &cpu, reg_t const number) -> reg_t {
  auto const &csrs = cpu.csrs;
  switch (number) {
  // fcsr holds the state, fflags and frm are views of it
  case fflags:
    return csrs[fcsr] & fflags_mask;
  case frm:
    return (csrs[fcsr] >> frm_shift) & frm_mask;
  // vxsat and vxrm hold the state, vcsr is a view of both
  case vcsr:
    return (csrs[vxrm] << vcsr_vxrm_shift) | csrs[vxsat];
  default:
    return csrs[number];
  }
}

/// Write a CSR. Writes to read-only CSRs are ignored.
/// TODO(T5.2): illegal instruction trap
inline auto csr_write(CPU &cpu, reg_t const number, reg_t const value) -> void {
  auto &csrs = cpu.csrs;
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
  case misa:
    // Extensions can not be turned off, so writes have no effect
    break;
  default:
    if (!is_read_only_csr(number)) {
      csrs[number] = value;
    }
  }
}

// NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
