/**
 * @file
 * @author Daniel Schloms
 * @brief Access to the decode cache, and jit_of().
 */

#pragma once

#include <algorithm>
#include <cpu/cpu.hpp>
#include <decoder/decode_cache.hpp>
#include <isa/decode.hpp>
#include <isa/fetch.hpp>
#include <isa/traits.hpp>
#include <isa/translator.hpp>
#include <machine/machine.hpp>
#include <mmu/mmu.hpp>

#ifdef INTERPRETED
/// The translator of the interpreter (records nothing)
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
inline NullTranslator no_jit;
#endif

/// The translator of the instruction handlers: CPU::jit in the DBT, a
/// NullTranslator in the interpreter. Not a handler parameter, so the threaded
/// dispatch passes one argument less.
[[gnu::always_inline]] inline auto jit_of([[maybe_unused]] CPU &cpu)
    -> Translator & {
#ifdef INTERPRETED
  return no_jit;
#else
  return *cpu.jit;
#endif
}

/// Set up the decode cache for the immutable code, after the memory regions
/// are registered
inline auto decode_cache_init() -> void {
  auto &decode_cache = machine::instance.decode_cache;
  auto const ranges = MMU::get_direct_access_ranges();
  decode_cache.exec_begin = ranges.exec_begin;
  decode_cache.exec_end = std::min(ranges.exec_end, DecodeCache::limit);
}

/// The decode cache entry of the instruction at @a pc, decoded on first use.
/// nullptr if @a pc is not in immutable code, misaligned or not fetchable:
/// then decode without the cache.
[[gnu::always_inline]] inline auto cached_entry(isa::addr_t const pc)
    -> DecodeCache::Entry * {
  auto &decode_cache = machine::instance.decode_cache;
  if (pc - decode_cache.exec_begin >=
          decode_cache.exec_end - decode_cache.exec_begin ||
      pc % isa::insn_alignment != 0) [[unlikely]] {
    return nullptr;
  }
  // pc < exec_end <= limit
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access,cppcoreguidelines-pro-bounds-constant-array-index)
  auto &entry = decode_cache.entries[pc / isa::insn_alignment];
  if (entry.handler == nullptr) [[unlikely]] {
    if (!isa::fetch(pc, entry.insn)) {
      return nullptr;
    }
    entry.handler = isa::decode(entry.insn);
  }
  return &entry;
}
