/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V Zifencei extension.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/translations.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <semihosting/semihosting.hpp>
#include <utility/utility.hpp>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// --- Private globals ---

constexpr auto pc_increment = 4;

// --- Private function declarations ---

// --- Public function definitions ---

// Opcode MISC-MEM

auto insn_fence_i(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit, reg_t const imm12,
                  reg_t const rs1, reg_t const rd) -> void {
  // TODO: For now implemented as NOP
  (void)imm12;
  (void)rs1;
  (void)rd;
#ifdef PRINT_ASM
  cpu.asm_string += "    fence.i";
#endif
#ifndef INTERPRETED
  translate_nop(jit, cpu, pc_increment);
#endif
  cpu.write_pc_rel(pc_increment);
}