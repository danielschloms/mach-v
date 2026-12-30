/**
 * @file
 * @author Daniel Schloms
 * @brief The interface between the instruction semantics and a translator
 * (JIT backend): the TranslatorBackend concept and Translator. Every ISA has
 * this header, and defines NullTranslator and Translator.
 *
 * Every instruction executes its semantics and then, if the translator is
 * enabled, describes itself to it: operations as Op and Cmp, registers and
 * immediates as values known at translation time. Each translate_*() records
 * one instruction; lengths (len, not_taken_offset) are the PC increment, 4 or
 * 2. translate_call<F>(cpu, name, len, registers, args...) records a call of
 * F(&cpu, args...), which uses registers (exec_v(), CSRs of F, and atomic
 * instructions that access a device). translate_counter_call<F>() is the same
 * for an F that reads CPU::instruction_count.
 *
 * Translator is isa::BlockTranslator in the DBT build and NullTranslator in the
 * interpreter build. The instruction files use only Translator.
 */

#pragma once

#include <architecture/guest_registers.hpp>
#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <concepts>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <type_traits>
#ifndef INTERPRETED
#include <isa/block_translator.hpp>
#endif

// What the instruction semantics need of a translator (see the file comment).
// translate_call<F>(), translate_counter_call<F>() and
// translate_value_call<F>() are not checked, as F is arbitrary. Not in the
// docs, as Exhale has no concept pages.
template <typename T>
concept TranslatorBackend =
    requires(T &jit, CPU &cpu, reg_t const reg, Op const op, Cmp const cmp,
             SignOp const sign_op, bool const flag, size_t const bytes,
             AmoOp const amo_op, FpAccess const fp_access) {
      { jit.enabled } -> std::convertible_to<bool>;
      // The instruction leaves the block (jumps to a PC not known at
      // translation time, or changes how later instructions execute)
      jit.end_block();
      // The same, but always through an exit, never to an instruction of the
      // block, so that what the block requires is checked again
      jit.leave_block();
      // The block needs these states of mstatus (FS, VS)
      jit.require_states(reg);
      jit.translate_nop(cpu, reg);
      // rd = rs1 op rs2: (cpu, op, rs1, rs2, rd, len)
      jit.translate_op(cpu, op, reg, reg, reg, reg);
      // rd = rs1 op imm: (cpu, op, rs1, imm, rd, len)
      jit.translate_op_imm(cpu, op, reg, reg, reg, reg);
      // rd = rs1 cmp rs2: (cpu, cmp, rs1, rs2, rd, len)
      jit.translate_set(cpu, cmp, reg, reg, reg, reg);
      // rd = rs1 cmp imm: (cpu, cmp, rs1, imm, rd, len)
      jit.translate_set_imm(cpu, cmp, reg, reg, reg, reg);
      // rd = value: (cpu, rd, value, len)
      jit.translate_assign(cpu, reg, reg, reg);
      // (cpu, rd, rs1, offset, n_bytes, len, is_signed, direct), direct: this
      // time, it accessed plain memory
      jit.translate_load(cpu, reg, reg, reg, bytes, reg, flag, flag);
      // (cpu, rs2, rs1, offset, n_bytes, len, direct)
      jit.translate_store(cpu, reg, reg, reg, bytes, reg, flag);
      // Atomic instructions that accessed plain memory. False: not translated,
      // a call has to be. (cpu, op, rd, rs1, rs2, n_bytes, len), lr without rs2
      {
        jit.translate_amo(cpu, amo_op, reg, reg, reg, bytes, reg)
      } -> std::same_as<bool>;
      { jit.translate_lr(cpu, reg, reg, bytes, reg) } -> std::same_as<bool>;
      {
        jit.translate_sc(cpu, reg, reg, reg, bytes, reg)
      } -> std::same_as<bool>;
      // Load and store of an f register: (..., len, slow_path, direct)
      jit.translate_fp_load(cpu, reg, reg, reg, bytes, reg, fp_access, flag);
      jit.translate_fp_store(cpu, reg, reg, reg, bytes, reg, fp_access, flag);
      // Copies the low n_bytes: (cpu, rd, rs1, n_bytes, len)
      jit.translate_move_x_to_f(cpu, reg, reg, bytes, reg);
      jit.translate_move_f_to_x(cpu, reg, reg, bytes, reg);
      // (cpu, op, rd, rs1, rs2, n_bytes, len), f registers
      jit.translate_fp_sign(cpu, sign_op, reg, reg, reg, bytes, reg);
      // (cpu, cmp, rs1, rs2, taken_offset, not_taken_offset, recorded_taken)
      jit.translate_branch(cpu, cmp, reg, reg, reg, reg, flag);
      // (cpu, rd, offset, len)
      jit.translate_jal(cpu, reg, reg, reg);
      // (cpu, rd, rs1, offset, len)
      jit.translate_jalr(cpu, reg, reg, reg, reg);
      // An instruction that always traps: (cpu, cause, tval), as
      // take_instruction_trap()
      jit.translate_trap(cpu, reg, reg);
      // Return from a trap: updates mstatus, pc = mepc
      jit.translate_mret(cpu);
      // Zicsr: (cpu, op_bits, src, csr, rd), op_bits as csr_op_*
      jit.translate_csr(cpu, reg, reg, reg, reg);
    };

/// Translator of the interpreter build: enabled is a compile-time false, so
/// the instruction semantics contain no translation code.
// The members are called like those of a backend object (jit.translate_*())
// NOLINTBEGIN(readability-convert-member-functions-to-static)
// cppcheck-suppress-begin functionStatic
class NullTranslator {
public:
  [[no_unique_address]] std::false_type enabled; ///< Never records

  /// @name TranslatorBackend
  /// No-ops.
  ///@{
  auto end_block() -> void {}
  auto leave_block() -> void {}
  auto require_states(reg_t /*states*/) -> void {}
  auto require_legal_frm() -> void {}
  auto translate_nop(CPU & /*cpu*/, reg_t /*len*/) -> void {}
  auto translate_op(CPU & /*cpu*/, Op /*op*/, reg_t /*rs1*/, reg_t /*rs2*/,
                    reg_t /*rd*/, reg_t /*len*/) -> void {}
  auto translate_op_imm(CPU & /*cpu*/, Op /*op*/, reg_t /*rs1*/, reg_t /*imm*/,
                        reg_t /*rd*/, reg_t /*len*/) -> void {}
  auto translate_set(CPU & /*cpu*/, Cmp /*cmp*/, reg_t /*rs1*/, reg_t /*rs2*/,
                     reg_t /*rd*/, reg_t /*len*/) -> void {}
  auto translate_set_imm(CPU & /*cpu*/, Cmp /*cmp*/, reg_t /*rs1*/,
                         reg_t /*imm*/, reg_t /*rd*/, reg_t /*len*/) -> void {}
  auto translate_assign(CPU & /*cpu*/, reg_t /*rd*/, reg_t /*value*/,
                        reg_t /*len*/) -> void {}
  auto translate_load(CPU & /*cpu*/, reg_t /*rd*/, reg_t /*rs1*/,
                      reg_t /*offset*/, size_t /*n_bytes*/, reg_t /*len*/,
                      bool /*is_signed*/, bool /*direct*/) -> void {}
  auto translate_store(CPU & /*cpu*/, reg_t /*rs2*/, reg_t /*rs1*/,
                       reg_t /*offset*/, size_t /*n_bytes*/, reg_t /*len*/,
                       bool /*direct*/) -> void {}
  auto translate_amo(CPU & /*cpu*/, AmoOp /*op*/, reg_t /*rd*/, reg_t /*rs1*/,
                     reg_t /*rs2*/, size_t /*n_bytes*/, reg_t /*len*/) -> bool {
    return false;
  }
  auto translate_lr(CPU & /*cpu*/, reg_t /*rd*/, reg_t /*rs1*/,
                    size_t /*n_bytes*/, reg_t /*len*/) -> bool {
    return false;
  }
  auto translate_sc(CPU & /*cpu*/, reg_t /*rd*/, reg_t /*rs1*/, reg_t /*rs2*/,
                    size_t /*n_bytes*/, reg_t /*len*/) -> bool {
    return false;
  }
  auto translate_fp_load(CPU & /*cpu*/, reg_t /*rd*/, reg_t /*rs1*/,
                         reg_t /*offset*/, size_t /*n_bytes*/, reg_t /*len*/,
                         FpAccess /*slow_path*/, bool /*direct*/) -> void {}
  auto translate_fp_store(CPU & /*cpu*/, reg_t /*rs2*/, reg_t /*rs1*/,
                          reg_t /*offset*/, size_t /*n_bytes*/, reg_t /*len*/,
                          FpAccess /*slow_path*/, bool /*direct*/) -> void {}
  auto translate_move_x_to_f(CPU & /*cpu*/, reg_t /*rd*/, reg_t /*rs1*/,
                             size_t /*n_bytes*/, reg_t /*len*/) -> void {}
  auto translate_move_f_to_x(CPU & /*cpu*/, reg_t /*rd*/, reg_t /*rs1*/,
                             size_t /*n_bytes*/, reg_t /*len*/) -> void {}
  auto translate_fp_sign(CPU & /*cpu*/, SignOp /*op*/, reg_t /*rd*/,
                         reg_t /*rs1*/, reg_t /*rs2*/, size_t /*n_bytes*/,
                         reg_t /*len*/) -> void {}
  auto translate_branch(CPU & /*cpu*/, Cmp /*cmp*/, reg_t /*rs1*/,
                        reg_t /*rs2*/, reg_t /*taken_offset*/,
                        reg_t /*not_taken_offset*/, bool /*recorded_taken*/)
      -> void {}
  auto translate_jal(CPU & /*cpu*/, reg_t /*rd*/, reg_t /*offset*/,
                     reg_t /*len*/) -> void {}
  auto translate_jalr(CPU & /*cpu*/, reg_t /*rd*/, reg_t /*rs1*/,
                      reg_t /*offset*/, reg_t /*len*/) -> void {}
  auto translate_trap(CPU & /*cpu*/, reg_t /*cause*/, reg_t /*tval*/) -> void {}
  auto translate_mret(CPU & /*cpu*/) -> void {}
  auto translate_csr(CPU & /*cpu*/, reg_t /*op_bits*/, reg_t /*src*/,
                     reg_t /*csr*/, reg_t /*rd*/) -> void {}
  template <auto F, typename Rd, typename... Operands>
  auto translate_value_call(CPU & /*cpu*/, char const * /*name*/, reg_t /*len*/,
                            Rd /*rd*/, Operands... /*operands*/) -> void {}
  template <auto F, typename... Args>
  auto translate_call(CPU & /*cpu*/, char const * /*name*/, reg_t /*len*/,
                      GuestRegisters /*registers*/, Args... /*args*/) -> void {}
  template <auto F, typename... Args>
  auto translate_counter_call(CPU & /*cpu*/, char const * /*name*/,
                              reg_t /*len*/, GuestRegisters /*registers*/,
                              Args... /*args*/) -> void {}
  ///@}
};
// cppcheck-suppress-end functionStatic
// NOLINTEND(readability-convert-member-functions-to-static)

static_assert(TranslatorBackend<NullTranslator>);

/// The translator the instruction semantics record into
#ifdef INTERPRETED
using Translator = NullTranslator;
#else
using Translator = isa::BlockTranslator;
static_assert(TranslatorBackend<Translator>);
#endif
