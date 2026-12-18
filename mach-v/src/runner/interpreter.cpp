/**
 * @file
 * @brief Run loop of the interpreting simulator.
 */

#include "trace.hpp"
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/decoder.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <mmu/mmu.hpp>
#include <runner/interpreter.hpp>

auto Interpreter::run() -> void {
  auto &cpu = cpu_;
  // Without a JIT, GCCJIT is an empty placeholder
  auto jit = gccjit::GCCJIT(0, nullptr, nullptr, nullptr);
#ifndef PRINT_ASM
  // Local copies, so they can stay in registers across handler calls
  auto const cache_base = decode_cache.base;
  auto const cache_size = decode_cache.size;
  auto *const cache_entries = decode_cache.entries;
#endif
  while (!cpu.exit) {
#ifndef PRINT_ASM
    // Fast path: instructions from immutable code are decoded only once. The
    // handlers chain to the following instructions themselves (threaded
    // dispatch, see decoder.cpp).
    if (auto const offset = cpu.pc - cache_base;
        offset < cache_size && (offset & 1U) == 0U) [[likely]] {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
      auto &entry = cache_entries[offset >> 1U];
      if (entry.handler == nullptr) [[unlikely]] {
        if (!MMU::fetch(cpu.pc, entry.insn)) {
          break;
        }
        entry.handler = decode_lookup(entry.insn);
      }
      cpu.instruction_count++;
      entry.handler(cpu, jit, entry.insn);
      continue;
    }
#endif
    Instruction instruction = 0;
    if (!MMU::fetch(cpu.pc, instruction)) {
      // TODO: should trap
      break;
    }
    cpu.instruction_count++;
    decode(cpu, jit, instruction);
#ifdef PRINT_ASM
    print_trace(cpu);
#endif
  }
}
