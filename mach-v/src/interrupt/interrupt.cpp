/**
 * @file
 * @author Daniel Schloms
 * @brief Machine timer interrupts (CLINT), also called from JIT code.
 */

#include <cpu/cpu.hpp>
#include <interrupt/interrupt.hpp>
#include <periphery/clint/clint.hpp>

// --- Private globals ---

CPU *cpu = nullptr;
Clint<1> *clint = nullptr;

// --- Public function definitions ---

auto init_interrupt(CPU *cpu_in, Clint<1> *clint_in) -> void {
  cpu = cpu_in;
  clint = clint_in;
}

extern "C" auto jit_update_clint() -> void { clint->update(); }
extern "C" auto jit_handle_interrupts()
    -> bool { // Return if machine interrupts are disabled
  if (!((cpu->csrs[mstatus] >> mstatus_mie) & 1)) {
    return false;
  }

  // Currently only timer interrupt is considered (mip.MTI)
  if (cpu->csrs[mip] & (1U << mti)) {
    // Set previous machine interrupt enable bit if machine interrupts are
    // enabled, i.e. set mstatus.MPIE bit if mstatus.MIE is set
    cpu->csrs[mstatus] &= clear_bit_mask(mstatus_mpie);
    auto const mie_bit = cpu->csrs[mstatus] & (reg_t{1} << mstatus_mie);
    cpu->csrs[mstatus] |= mie_bit << (mstatus_mpie - mstatus_mie);
    // Disable global machine interrupt enable, i.e. clear mstatus.MIE
    cpu->csrs[mstatus] &= clear_bit_mask(mstatus_mie);
    cpu->csrs[mepc] = cpu->pc;
    cpu->csrs[mcause] = m_machine_timer_interrupt;
    cpu->write_pc_abs(cpu->csrs[mtvec]);
    return true;
  }
  return false;
}