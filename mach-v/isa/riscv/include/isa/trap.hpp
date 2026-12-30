/**
 * @file
 * @author Daniel Schloms
 * @brief Traps that the run loops take. Every ISA has this header with the same
 * names.
 */

#pragma once

#include <cpu/cpu.hpp>

namespace isa {

/// Take the instruction access fault of a failed fetch() at cpu.pc
[[gnu::cold]] auto take_instruction_access_fault(CPU &cpu) -> void;

} // namespace isa
