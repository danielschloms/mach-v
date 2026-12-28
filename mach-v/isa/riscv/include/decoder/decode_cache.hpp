/**
 * @file
 * @author Daniel Schloms
 * @brief DecodeCache, the storage of decoded instructions. It is used through
 * decoder.hpp.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <array>
#include <isa/traits.hpp>
#include <machine/config.hpp>

class CPU;

/// Handler of a decoded instruction: extracts the operands from @a insn and
/// executes (and translates) it
using DecodeHandler = auto (*)(CPU &cpu, Instruction insn) -> void;

/**
 * @brief Decoded instructions, indexed by PC / isa::insn_alignment.
 *
 * Covers the whole memory, but only instructions of immutable code
 * (MMU::DirectAccessRanges) are filled in, by cached_entry(). Used by the
 * interpreter, and by the DBT while it interprets.
 */
struct DecodeCache {
  /// A decoded instruction
  struct Entry {
    DecodeHandler handler = nullptr; ///< nullptr: not decoded yet
    Instruction insn = 0;            ///< The instruction word
  };

  /// PCs below limit have an entry
  static constexpr reg_t limit = machine::memory_size;
  reg_t exec_begin = 0; ///< Start of immutable code
  reg_t exec_end = 0;   ///< End of immutable code
  /// Zero initialized, so only pages of executed code get backed. Aligned, so
  /// that no entry crosses a cache line of the host.
  alignas(64) std::array<Entry, limit / isa::insn_alignment> entries{};
};
