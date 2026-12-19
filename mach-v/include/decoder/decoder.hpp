/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the decoder API.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <machine/config.hpp>
#include <mmu/mmu.hpp>

/**
 * @brief Decodes and executes (and, in DBT mode, translates) one instruction.
 */
auto decode(CPU &cpu, Instruction insn) -> void;
/**
 * @brief Executes one decoded instruction. The handler extracts the operand
 * fields from @a insn and executes (and, in DBT mode, translates) it.
 */
using DecodeHandler = auto (*)(CPU &cpu, Instruction insn) -> void;

#ifdef INTERPRETED
// Passed to the instruction semantics, which do not use it in this build
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
inline gccjit::GCCJIT no_jit;
#endif

/**
 * @brief The translator of the instruction handlers: the DBT's current one
 * (CPU::jit), or an empty placeholder in the interpreter. Handlers do not take
 * it as a parameter, so the interpreter's threaded dispatch passes one
 * argument less.
 */
[[gnu::always_inline]] inline auto jit_of([[maybe_unused]] CPU &cpu)
    -> gccjit::GCCJIT & {
#ifdef INTERPRETED
  return no_jit;
#else
  return *cpu.jit;
#endif
}

/**
 * @brief Decode an instruction into its handler, without executing it.
 *
 * The result only depends on @a insn, so it can be cached per PC as long as
 * the instruction memory does not change.
 */
auto decode_lookup(Instruction insn) -> DecodeHandler;

/**
 * @brief Caches decoded instructions, indexed by PC / 2. The entries cover the
 * whole memory, so the threaded dispatch only compares the PC with a constant,
 * but only instructions of immutable code (MMU::DirectAccessRanges) are filled
 * in (cached_entry()). Used by the interpreter, and by the DBT simulator while
 * it interprets.
 */
struct DecodeCache {
  struct Entry {
    DecodeHandler handler = nullptr;
    Instruction insn = 0;
  };

  // PCs below limit have an entry
  static constexpr reg_t limit = machine::memory_size;
  // Immutable code
  reg_t exec_begin = 0;
  reg_t exec_end = 0;
  // Zero initialized, so only pages of executed code get backed
  std::array<Entry, limit / 2> entries{};
};

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
extern DecodeCache decode_cache;

/**
 * @brief Set up the decode cache for the immutable code range. Call after the
 * memory regions have been registered.
 */
auto decode_cache_init() -> void;

/**
 * @brief The decode cache entry of the instruction at pc, decoded on first
 * use. nullptr if pc is not in immutable code (or not aligned, or cannot be
 * fetched): then fetch and decode it without the cache.
 */
[[gnu::always_inline]] inline auto cached_entry(reg_t const pc)
    -> DecodeCache::Entry * {
  if (pc - decode_cache.exec_begin >=
          decode_cache.exec_end - decode_cache.exec_begin ||
      (pc & 1U) != 0U) [[unlikely]] {
    return nullptr;
  }
  // pc < exec_end <= limit
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access,cppcoreguidelines-pro-bounds-constant-array-index)
  auto &entry = decode_cache.entries[pc >> 1U];
  if (entry.handler == nullptr) [[unlikely]] {
    if (!MMU::fetch(pc, entry.insn)) {
      return nullptr;
    }
    entry.handler = decode_lookup(entry.insn);
  }
  return &entry;
}
