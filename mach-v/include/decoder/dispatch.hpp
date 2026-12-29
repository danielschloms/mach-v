/**
 * @file
 * @author Daniel Schloms
 * @brief Threaded dispatch: instruction handlers call the next one themselves.
 */

#pragma once

#include <cpu/cpu.hpp>
#include <decoder/decode_cache.hpp>
#include <decoder/decoder.hpp>
#include <isa/traits.hpp>
#include <machine/machine.hpp>

// Not with PRINT_ASM: the run loop prints the trace of each instruction
#ifndef PRINT_ASM
#ifdef __clang__
#define MACHV_MUSTTAIL [[clang::musttail]]
#define MACHV_THREADED_DISPATCH
#elifdef __has_cpp_attribute
#if __has_cpp_attribute(gnu::musttail)
#define MACHV_MUSTTAIL [[gnu::musttail]]
#define MACHV_THREADED_DISPATCH
#endif
#endif
#endif

#ifdef MACHV_THREADED_DISPATCH
/// Tail call the handler of the next instruction if it is in the decode cache,
/// instead of returning to the run loop. Guaranteed tail calls keep the stack
/// flat. In the DBT, only instructions of the known (not yet compiled) block
/// jit.dispatch_block are chained, at most jit.dispatch_budget of them, so that
/// the run loop still sees every block boundary and regularly gets back
/// control.
///
/// cpu.pc has to be a multiple of isa::insn_alignment, which is not checked.
/// @a insn is only there because a tail call needs the signature of the caller.
[[gnu::always_inline]] inline auto
dispatch_next(CPU &cpu, [[maybe_unused]] isa::Insn const insn) -> void {
  // Fall back to the run loop on uncached or out of range PCs
#ifndef INTERPRETED
  auto &jit = jit_of(cpu);
  if (jit.dispatch_budget == 0 ||
      cpu.pc_target_map.find(cpu.pc) != jit.dispatch_block) {
    return;
  }
  --jit.dispatch_budget;
#endif
  if (cpu.pc >= DecodeCache::limit) {
    return;
  }
  // pc < limit
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access,cppcoreguidelines-pro-bounds-constant-array-index)
  auto const &entry =
      machine::instance.decode_cache.entries[cpu.pc / isa::insn_alignment];
  if (entry.handler == nullptr) {
    return;
  }
  cpu.instruction_count++;
  // A tail call: musttail needs the return of the (void) call
  // NOLINTNEXTLINE(readability-avoid-return-with-void-value)
  MACHV_MUSTTAIL return entry.handler(cpu, entry.insn);
}
/// The end of a handler, with the parameters cpu and insn: dispatch_next(). A
/// macro, as the tail call has to return from the handler.
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define MACHV_DISPATCH_NEXT() MACHV_MUSTTAIL return dispatch_next(cpu, insn)
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define MACHV_DISPATCH_NEXT() (void)0
#endif
