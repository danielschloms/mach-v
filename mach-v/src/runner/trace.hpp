/**
 * @file
 * @author Daniel Schloms
 * @brief Instruction trace output of the run loops (PRINT_ASM, PRINT_RW).
 */

#pragma once

#ifdef PRINT_ASM

#include <cpu/cpu.hpp>
#include <format>
#include <isa/traits.hpp>
#include <mmu/mmu.hpp>
#include <print>

/// Starts the trace line of @a insn at cpu.pc: address and encoding. The
/// handler adds the disassembly.
inline auto start_trace(CPU &cpu, isa::Insn const insn) -> void {
  auto const n_digits = 2 * isa::insn_size(insn);
  cpu.asm_string = std::format("{:08x}    {:0{}x}", cpu.pc, insn, n_digits);
}

/// Prints the trace of the last executed instruction
inline auto print_trace(CPU &cpu) -> void {
#ifdef PRINT_RW
  std::print("{}{}", cpu.state.reads, MMU::traced_reads);
#endif
  std::println("{}", cpu.asm_string);
#ifdef PRINT_RW
  std::print("{}{}", cpu.state.writes, MMU::traced_writes);
  std::println("==========");
  cpu.state.reads.clear();
  cpu.state.writes.clear();
  MMU::traced_reads.clear();
  MMU::traced_writes.clear();
#endif
}

#endif
