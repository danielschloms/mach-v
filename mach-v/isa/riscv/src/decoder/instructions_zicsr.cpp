/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V Zicsr extension.
 */

#include "instructions_common.hpp"
#include "instructions_float_common.hpp"
#include <architecture/csr_access.hpp>
#include <architecture/guest_registers.hpp>
#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <architecture/trap.hpp>
#include <cpu/cpu.hpp>
#include <decoder/instructions.hpp>
#include <isa/translator.hpp>

// --- Private function definitions ---

namespace {

// Set and clear do not write the CSR if src is x0 or 0
constexpr auto writes_csr(reg_t const op_bits, reg_t const src) -> bool {
  return (op_bits & ~csr_op_imm) == csr_op_rw || src != 0;
}

// rd = csr, then csr = src (csr_op_rw), csr |= src (csr_op_rs) or csr &= ~src
// (csr_op_rc). src is a register index, or with csr_op_imm the immediate
// itself.
//
// Compiled code must not run with a reserved frm
// (Translator::require_legal_frm()): an instruction that would lead to one has
// no effect there and returns false, and the interpreter repeats it.
template <reg_t OpBits, bool Compiled>
auto access_csr(CPU *cpu, reg_t const rd, reg_t const src, reg_t const csr)
    -> bool {
  constexpr auto is_imm = (OpBits & csr_op_imm) != 0;
  constexpr auto kind = OpBits & ~csr_op_imm;
  auto const old = csr_read(*cpu, csr);
  if (writes_csr(OpBits, src)) {
    auto value = is_imm ? src : cpu->state.read_reg(src);
    if constexpr (kind == csr_op_rs) {
      value = old | value;
    } else if constexpr (kind == csr_op_rc) {
      value = old & ~value;
    }
    csr_write(*cpu, csr, value);
    if (Compiled && fpu::is_frm_reserved(cpu)) [[unlikely]] {
      csr_write(*cpu, csr, old);
      return false;
    }
  }
  cpu->state.write_reg(rd, old);
  return true;
}

template <reg_t OpBits>
auto exec_zicsr(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
                reg_t const rd, reg_t const src, reg_t const csr) -> void {
  constexpr reg_t len = 4;
  constexpr auto is_imm = (OpBits & csr_op_imm) != 0;
#ifdef PRINT_ASM
  if constexpr (is_imm) {
    shape::trace(cpu, "{} {}, {}, {}", name, shape::abi(rd), csr_name(csr),
                 src);
  } else {
    shape::trace(cpu, "{} {}, {}, {}", name, shape::abi(rd), csr_name(csr),
                 shape::abi(src));
  }
#endif
  if (!is_legal_csr_access(cpu, csr, writes_csr(OpBits, src))) [[unlikely]] {
    // Not translated: the block ends here, the trap handler is not part of it
    jit.end_block();
    take_illegal_instruction(cpu);
    return;
  }
  access_csr<OpBits, false>(&cpu, rd, src, csr);
  if (jit.enabled) {
    jit.require_states(csr_state(csr));
    if (csr == mstatus && writes_csr(OpBits, src)) {
      // The states may change, and are checked when a block is entered
      jit.leave_block();
    }
    if (is_plain_csr(csr)) {
      jit.translate_csr(cpu, OpBits, src, csr, rd);
    } else {
      auto const registers =
          is_imm ? writes(XReg{rd}) : reads(XReg{src}) | writes(XReg{rd});
      if (is_counter_csr(csr)) {
        jit.translate_counter_call<&access_csr<OpBits, true>>(
            cpu, "csr_counter", len, registers, rd, src, csr);
      } else {
        jit.translate_call<&access_csr<OpBits, true>>(cpu, "csr_call", len,
                                                      registers, rd, src, csr);
      }
    }
  }
  cpu.write_pc_rel(len);
}

} // namespace

// --- Public function definitions ---

// Opcode SYSTEM

auto insn_csrrw(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const csr) -> void {
  exec_zicsr<csr_op_rw>(cpu, jit, "csrrw", rd, rs1, csr);
}

auto insn_csrrs(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const csr) -> void {
  exec_zicsr<csr_op_rs>(cpu, jit, "csrrs", rd, rs1, csr);
}

auto insn_csrrc(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                reg_t const csr) -> void {
  exec_zicsr<csr_op_rc>(cpu, jit, "csrrc", rd, rs1, csr);
}

auto insn_csrrwi(CPU &cpu, Translator &jit, reg_t const rd, reg_t const csr,
                 reg_t const zimm5) -> void {
  exec_zicsr<csr_op_rw | csr_op_imm>(cpu, jit, "csrrwi", rd, zimm5, csr);
}

auto insn_csrrsi(CPU &cpu, Translator &jit, reg_t const rd, reg_t const csr,
                 reg_t const zimm5) -> void {
  exec_zicsr<csr_op_rs | csr_op_imm>(cpu, jit, "csrrsi", rd, zimm5, csr);
}

auto insn_csrrci(CPU &cpu, Translator &jit, reg_t const rd, reg_t const csr,
                 reg_t const zimm5) -> void {
  exec_zicsr<csr_op_rc | csr_op_imm>(cpu, jit, "csrrci", rd, zimm5, csr);
}
