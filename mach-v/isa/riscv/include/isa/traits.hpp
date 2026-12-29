/**
 * @file
 * @author Daniel Schloms
 * @brief What the rest of the simulator has to know about the ISA. Every ISA
 * has this header with the same names.
 */

#pragma once

#include <cstdint>

namespace isa {

/// An encoded instruction (compressed ones in the low 16 bits)
using Insn = uint32_t;

/// Every instruction starts at a multiple of this many bytes, a power of 2.
/// Tables with one entry per possible instruction depend on it. 2 for RISC-V
/// with compressed instructions.
inline constexpr unsigned insn_alignment = 2;

} // namespace isa
