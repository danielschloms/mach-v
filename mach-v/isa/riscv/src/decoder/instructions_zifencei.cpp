/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V Zifencei extension.
 */

#include "instructions_common.hpp"
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/instructions.hpp>
#include <isa/translator.hpp>

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// --- Public function definitions ---

// Opcode MISC-MEM

auto insn_fence_i(CPU &cpu, Translator &jit, [[maybe_unused]] reg_t const imm12,
                  [[maybe_unused]] reg_t const rs1,
                  [[maybe_unused]] reg_t const rd) -> void {
  // TODO(T5.5): drop cached and compiled code. A NOP is enough while
  // instructions are only cached for immutable code (see DecodeCache).
  shape::nop(cpu, jit, "fence.i");
}
