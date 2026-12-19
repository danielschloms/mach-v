/**
 * @file
 * @author Daniel Schloms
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
  while (!cpu.exit) {
#ifndef PRINT_ASM
    // Fast path: instructions from immutable code are decoded only once. The
    // handlers chain to the following instructions themselves (threaded
    // dispatch, see decoder.cpp).
    if (auto *const entry = cached_entry(cpu.pc); entry != nullptr) [[likely]] {
      cpu.instruction_count++;
      entry->handler(cpu, jit, entry->insn);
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
