/**
 * @file
 * @author Daniel Schloms
 * @brief Pending interrupts (mip).
 */

#include <architecture/csr.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <isa/interrupt.hpp>

auto isa::set_timer_interrupt(CPU &cpu, bool const pending) -> void {
  constexpr auto mtip_mask = reg_t{1} << mti;
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
  auto &pending_interrupts = cpu.state.csrs[mip];
  pending_interrupts = pending ? pending_interrupts | mtip_mask
                               : pending_interrupts & ~mtip_mask;
}
