/**
 * @file
 * @author Daniel Schloms
 * @brief What the rest of the simulator has to know about the ISA. Every ISA
 * has this header with the same names.
 */

#pragma once

#include <cstdint>
#include <machine/config.hpp>

namespace isa {

/// An encoded instruction (compressed ones in the low 16 bits)
using Insn = uint32_t;

/// A guest address, also of a device, or an offset between two. As wide as a
/// register for RISC-V, but an address and not the value of a register (reg_t).
using addr_t = machine::xlen_uint;

/// Every instruction starts at a multiple of this many bytes, a power of 2.
/// Tables with one entry per possible instruction depend on it. 2 for RISC-V
/// with compressed instructions.
inline constexpr unsigned insn_alignment = 2;

/// Size of @a insn in bytes
constexpr auto insn_size(Insn const insn) -> unsigned {
  return (insn & 3U) == 3U ? 4 : 2;
}

} // namespace isa
