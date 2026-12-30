/**
 * @file
 * @author Daniel Schloms
 * @brief Interrupts that devices report to a hart. Every ISA has this header
 * with the same names.
 */

#pragma once

#include <cpu/cpu.hpp>

namespace isa {

/// Set whether the timer interrupt of the hart is pending
auto set_timer_interrupt(CPU &cpu, bool pending) -> void;

} // namespace isa
