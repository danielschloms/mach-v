/**
 * @file
 * @author Daniel Schloms
 * @brief Fetching a RISC-V instruction, which is 16 or 32 bits wide. Every ISA
 * has this header with the same names.
 */

#pragma once

#include <cstdint>
#include <cstring>
#include <isa/traits.hpp>
#include <mmu/mmu.hpp>

namespace isa {

/// fetch() of an instruction at the end of an executable region, or outside of
/// all of them
[[gnu::noinline, gnu::cold]] inline auto fetch_halves(addr_t const pc,
                                                      Insn &out) -> bool {
  // A compressed instruction may be the last one of a region, with nothing
  // executable after it
  auto const *const low_bytes = MMU::executable_bytes(pc, 2);
  if (low_bytes == nullptr) {
    return false;
  }
  uint16_t low = 0;
  uint16_t high = 0;
  std::memcpy(&low, low_bytes, sizeof(low));
  if ((low & 3U) == 3U) {
    // 32 bits wide
    auto const *const high_bytes = MMU::executable_bytes(pc + 2, 2);
    if (high_bytes == nullptr) {
      return false;
    }
    std::memcpy(&high, high_bytes, sizeof(high));
  }
  out = low | (static_cast<Insn>(high) << 16U);
  return true;
}

/// Fetch the instruction at @a pc into @a out. The upper 16 bits of a
/// compressed instruction are undefined. False (out untouched): access fault.
inline auto fetch(addr_t const pc, Insn &out) -> bool {
  auto const *const bytes = MMU::executable_bytes(pc, sizeof(out));
  if (bytes == nullptr) [[unlikely]] {
    return fetch_halves(pc, out);
  }
  // False positive: the copy has the size of out
  // cppcheck-suppress bufferAccessOutOfBounds
  std::memcpy(&out, bytes, sizeof(out));
  return true;
}

/// The address that caused the instruction access fault of a failed fetch() at
/// @a pc: @a pc, or @a pc + 2 if only the upper half of the instruction is not
/// executable
inline auto instruction_access_fault_address(addr_t const pc) -> addr_t {
  return MMU::executable_bytes(pc, 2) != nullptr ? pc + 2 : pc;
}

} // namespace isa
