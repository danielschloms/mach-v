/**
 * @file
 * @author Daniel Schloms
 * @brief Instruction trace output of the run loops (PRINT_ASM, PRINT_RW).
 */

#pragma once

#ifdef PRINT_ASM

#include <cpu/cpu.hpp>
#include <mmu/mmu.hpp>
#include <print>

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
