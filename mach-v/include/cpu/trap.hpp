/**
 * @file
 * @author Daniel Schloms
 * @brief Taking a trap, also called from JIT code.
 */

#pragma once

#include <architecture/csr.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>

/// Take the exception @a cause of the instruction at cpu->pc: set mepc,
/// mcause, mtval and mstatus, and jump to the base address of mtvec (only
/// interrupts are vectored). @a tval is the value for mtval, 0 if the exception
/// has none.
// NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
inline auto take_trap(CPU *const cpu, reg_t const cause, reg_t const tval)
    -> void {
  auto &csrs = cpu->csrs;
  csrs[mepc] = cpu->pc;
  csrs[mcause] = cause;
  csrs[mtval] = tval;
  // MPIE = MIE, MIE = 0, MPP = M (the only privilege level)
  auto const status = csrs[mstatus];
  auto const mpie_bit = (status & mstatus_mie_mask)
                        << (mstatus_mpie - mstatus_mie);
  csrs[mstatus] = (status & ~(mstatus_mie_mask | mstatus_mpie_mask)) |
                  mpie_bit | mstatus_mpp_m;
  cpu->write_pc_abs(csrs[mtvec] & ~mtvec_mode_mask);
}
// NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
