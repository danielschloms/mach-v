/**
 * @file
 * @author Daniel Schloms
 * @brief Run loop of the interpreting simulator.
 */

#include "trace.hpp"
#include <architecture/riscv.hpp>
#include <architecture/trap.hpp>
#include <cpu/cpu.hpp>
#include <decoder/decoder.hpp>
#include <isa/decode.hpp>
#include <isa/fetch.hpp>
#include <isa/traits.hpp>
#include <runner/interpreter.hpp>

auto Interpreter::run() -> void {
  auto &cpu = cpu_;
  while (true) {
#ifndef PRINT_ASM
    // Fast path: instructions from immutable code are decoded only once. The
    // handlers chain to the following instructions themselves (threaded
    // dispatch, see decoder/dispatch.hpp).
    if (auto *const entry = cached_entry(cpu.pc); entry != nullptr) [[likely]] {
      cpu.instruction_count++;
      entry->handler(cpu, entry->insn);
      continue;
    }
#endif
    isa::Insn instruction = 0;
    if (!isa::fetch(cpu.pc, instruction)) {
      take_instruction_access_fault(cpu);
      continue;
    }
    cpu.instruction_count++;
#ifdef PRINT_ASM
    start_trace(cpu, instruction);
#endif
    isa::decode(instruction)(cpu, instruction);
#ifdef PRINT_ASM
    print_trace(cpu);
#endif
  }
}
