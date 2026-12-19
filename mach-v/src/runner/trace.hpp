/**
 * @file
 * @author Daniel Schloms
 * @brief Instruction trace output of the run loops (PRINT_ASM, PRINT_RW).
 */

#pragma once

#ifdef PRINT_ASM

#include <cpu/cpu.hpp>
#include <print>

/// Prints the trace of the last executed instruction
inline auto print_trace(CPU &cpu) -> void {
#ifdef PRINT_RW
  std::print("{}", cpu.reads);
  cpu.reads = "";
#endif
  std::println("{}", cpu.asm_string);
#ifdef PRINT_RW
  std::print("{}", cpu.writes);
  cpu.writes = "";
  std::println("==========");
#endif
}

#endif
