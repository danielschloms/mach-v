/**
 * @file
 * @author Daniel Schloms
 * @brief The decoder: instruction handlers, access to the decode cache and
 * jit_of().
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/decode_cache.hpp>
#include <isa/fetch.hpp>
#include <isa/traits.hpp>
#include <jit/translator.hpp>
#include <machine/machine.hpp>

/// Decode and execute one instruction (and translate it, if recording)
auto decode(CPU &cpu, Instruction insn) -> void;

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

/// The handler of @a insn, without executing it. Depends only on @a insn, so
/// it can be cached per PC while the code does not change.
auto decode_lookup(Instruction insn) -> DecodeHandler;

/// Set up the decode cache for the immutable code, after the memory regions
/// are registered
auto decode_cache_init() -> void;

/// The decode cache entry of the instruction at @a pc, decoded on first use.
/// nullptr if @a pc is not in immutable code, misaligned or not fetchable:
/// then decode without the cache.
[[gnu::always_inline]] inline auto cached_entry(reg_t const pc)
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
    entry.handler = decode_lookup(entry.insn);
  }
  return &entry;
}
