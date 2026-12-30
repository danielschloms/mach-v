/**
 * @file
 * @author Daniel Schloms
 * @brief Taking a trap, also called from JIT code.
 */

#pragma once

#include <architecture/csr.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>

/// End the simulation instead of taking a trap (CPU::stop_on_trap)
[[noreturn]] auto stop_at_trap(reg_t pc, reg_t cause, reg_t tval) -> void;

/// Take the exception @a cause of the instruction at cpu->pc: set mepc,
/// mcause, mtval and mstatus, and jump to the base address of mtvec (only
/// interrupts are vectored). @a tval is the value for mtval, 0 if the exception
/// has none.
// NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
inline auto take_trap(CPU *const cpu, reg_t const cause, reg_t const tval)
    -> void {
  if (cpu->stop_on_trap) [[unlikely]] {
    stop_at_trap(cpu->pc, cause, tval);
  }
  auto &csrs = cpu->state.csrs;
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

/// take_trap() for an instruction that was dispatched. It was counted then, but
/// does not retire. Also called by compiled code, whose block adds the
/// instruction to the count when it is left.
inline auto take_instruction_trap(CPU *const cpu, reg_t const cause,
                                  reg_t const tval) -> void {
  cpu->instruction_count--;
  take_trap(cpu, cause, tval);
}

/// Take the instruction access fault of a failed isa::fetch() at cpu.pc
[[gnu::cold]] auto take_instruction_access_fault(CPU &cpu) -> void;

/// Take the illegal instruction exception of the (32 bit) instruction at
/// cpu.pc
[[gnu::cold]] auto take_illegal_instruction(CPU &cpu) -> void;

/// Take the load access fault of the instruction at cpu.pc, whose guest read
/// failed (MMU::mmu_read())
[[gnu::cold]] auto take_load_access_fault(CPU &cpu) -> void;

/// The same for a store or AMO (MMU::mmu_write())
[[gnu::cold]] auto take_store_access_fault(CPU &cpu) -> void;
