/**
 * @file
 * @author Daniel Schloms
 * @brief What the rest of the simulator has to know about the ISA. Every ISA
 * has this header with the same names.
 */

#pragma once

#include <architecture/config.hpp>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace isa {

/// Name of the ISA in messages
inline constexpr std::string_view name = xlen == 64 ? "RV64" : "RV32";

/// An encoded instruction (compressed ones in the low 16 bits)
using Insn = uint32_t;

/// The value of an integer register
using reg_t = std::conditional_t<xlen == 64, uint64_t, uint32_t>;
/// The value of an integer register, signed
using signed_reg_t = std::make_signed_t<reg_t>;

/// Size of a vector register in bytes: the MMU is optimized for accesses of
/// this size
inline constexpr unsigned vector_register_bytes = vlen / 8;

/// A guest address, also of a device, or an offset between two. As wide as a
/// register for RISC-V, but an address and not the value of a register.
using addr_t = reg_t;

/// Every instruction starts at a multiple of this many bytes, a power of 2.
/// Tables with one entry per possible instruction depend on it. 2 for RISC-V
/// with compressed instructions.
inline constexpr unsigned insn_alignment = 2;

/// Size of @a insn in bytes
constexpr auto insn_size(Insn const insn) -> unsigned {
  return (insn & 3U) == 3U ? 4 : 2;
}

} // namespace isa
