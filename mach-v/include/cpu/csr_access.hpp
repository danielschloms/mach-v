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
#include <array>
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
  case mstatus:
    return false;
  default:
    return !is_zero_csr(number);
  }
}

/// csr_exists() of all CSR numbers
consteval auto find_existing_csrs() -> std::array<bool, n_csrs> {
  auto exists = std::array<bool, n_csrs>{};
  for (reg_t number = 0; number < n_csrs; number++) {
    exists.at(number) = csr_exists(number);
  }
  return exists;
}

/// A lookup is faster than csr_exists() for the interpreter
inline constexpr auto existing_csrs = find_existing_csrs();

/// The value of mstatus after @a value was written. Machine mode is the only
/// privilege level, so MPP always holds it, and the fields for the others
/// (e.g. MPRV, SPP) are 0. SD follows from FS and VS.
constexpr auto legal_mstatus(reg_t const value) -> reg_t {
  constexpr auto writable =
      mstatus_mie_mask | mstatus_mpie_mask | mstatus_fs_mask | mstatus_vs_mask;
  auto const is_dirty = (value & mstatus_fs_mask) == mstatus_fs_mask ||
                        (value & mstatus_vs_mask) == mstatus_vs_mask;
  return (value & writable) | mstatus_mpp_m |
         (is_dirty ? mstatus_sd_mask : reg_t{0});
}

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

/// Whether an access is legal: the CSR exists, and is not a read-only one if
/// the access writes
inline auto is_legal_csr_access(reg_t const number, bool const writes) -> bool {
  return existing_csrs[number] && !(writes && is_read_only_csr(number));
}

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

/// Write a CSR, which must not be a read-only one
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
  case mstatus:
    csrs[mstatus] = legal_mstatus(value);
    break;
  case misa:
    // Extensions can not be turned off, so writes have no effect
    break;
  default:
    if (!is_zero_csr(number)) {
      csrs[number] = value;
    }
  }
}

// NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
