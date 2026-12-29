/**
 * @file
 * @author Daniel Schloms
 * @brief The guest hart (CPU) and the PC to translation block map.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <isa/state.hpp>
#include <isa/traits.hpp>
#include <machine/config.hpp>
#include <string>
#include <unordered_map>
#include <vector>

namespace isa {
class BlockTranslator;
} // namespace isa

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic,
// cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

/**
 * @brief Maps guest PCs to translation block ids.
 *
 * A hot lookup of the DBT, so PCs in memory use a flat table indexed by
 * the PC; other PCs fall back to a hash map.
 */
class PcTargetMap {
public:
  static constexpr auto npos = static_cast<size_t>(-1); ///< No block

  PcTargetMap() : flat_(flat_entries, 0) {}

  /// The block id of @a pc, or npos
  [[nodiscard]] auto find(isa::addr_t const pc) const -> size_t {
    if (pc < flat_limit && pc % isa::insn_alignment == 0) [[likely]] {
      // Entries store id + 1, so that 0 means "no block"
      return static_cast<size_t>(flat_[pc / isa::insn_alignment]) - 1;
    }
    auto const it = overflow_.find(pc);
    return it == overflow_.end() ? npos : it->second;
  }

  /// Map @a pc to block @a id
  auto set(isa::addr_t const pc, size_t const id) -> void {
    if (pc < flat_limit && pc % isa::insn_alignment == 0 && id < flat_max_id)
        [[likely]] {
      flat_[pc / isa::insn_alignment] = static_cast<uint32_t>(id + 1);
      return;
    }
    overflow_[pc] = id;
  }

  /// Remove the block of @a pc
  auto erase(isa::addr_t const pc) -> void {
    if (pc < flat_limit && pc % isa::insn_alignment == 0) [[likely]] {
      flat_[pc / isa::insn_alignment] = 0;
      return;
    }
    overflow_.erase(pc);
  }

private:
  // Covers the memory (machine/config.hpp), with one entry for each address an
  // instruction can start at
  static constexpr isa::addr_t flat_limit = machine::memory_size;
  static constexpr size_t flat_entries = flat_limit / isa::insn_alignment;
  static constexpr size_t flat_max_id = UINT32_MAX - 1;

  std::vector<uint32_t> flat_;
  std::unordered_map<isa::addr_t, size_t> overflow_;
};

/// The guest hart: what the run loops need of it, and the state that the ISA
/// defines
///
/// Aligned to a page because it lives in the stack frame of main(). The frames
/// of the functions main() calls then start at the end of a page, while the
/// members in constant use are at the start of one. If both have the same
/// offset in a page, the host mistakes loads of one for loads of the other's
/// pending stores, which made vector loops up to 7 % slower.
class alignas(4096) CPU {
public:
  reg_t pc = 0;                   ///< Program counter
  uint64_t instruction_count = 0; ///< Retired instructions
#ifndef INTERPRETED
  /// The translator the instruction handlers record into (or a disabled one),
  /// set by the DBT before it runs them
  isa::BlockTranslator *jit = nullptr;
#endif
  /// Traps end the simulation (--stop-on-trap)
  bool stop_on_trap = false;

  /// The registers. Near the start, because their offset is part of most
  /// instructions of the host: up to 127, it takes 1 byte, else 4.
  isa::State state;

  PcTargetMap pc_target_map; ///< Translation blocks by PC

#ifdef PRINT_ASM
  /// The current instruction for the trace: PC, encoding and disassembly
  std::string asm_string;
#endif

  /// A CPU that starts at @a entry
  explicit CPU(reg_t const entry) : pc(entry) {}
  CPU() = default;

  auto write_pc_abs(reg_t const value) -> void { pc = value; } ///< pc = value
  /// pc += offset
  auto write_pc_rel(reg_t const offset) -> void { pc += offset; }
};

// offsetof is optional for types like CPU (not standard-layout, because of
// PcTargetMap), but Clang and GCC support it
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
static_assert(offsetof(CPU, state) == 64);
#pragma GCC diagnostic pop

/// Loads or stores f register @a freg at @a address, through the MMU. False:
/// access fault.
using FpAccess = auto (*)(CPU *cpu, reg_t freg, reg_t address) -> bool;

// NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic,
// cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)