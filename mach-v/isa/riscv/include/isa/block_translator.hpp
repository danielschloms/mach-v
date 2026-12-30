/**
 * @file
 * @author Daniel Schloms
 * @brief isa::BlockTranslator, the translator of RISC-V instructions. Every ISA
 * has this header with the same names.
 */

#pragma once

#ifndef INTERPRETED

#include <architecture/guest_registers.hpp>
#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/wrapper.hpp>
#include <libgccjit.h>
#include <vector>

namespace isa {

/// Records one translation block of RISC-V instructions
class BlockTranslator : public gccjit::GCCJIT {
public:
  using GCCJIT::GCCJIT;

  /// The block contains an instruction that is illegal while one of @a states
  /// (mstatus_fs_mask, mstatus_vs_mask) is off. It is then interpreted: the
  /// block function checks mstatus once, when it is entered. Instructions that
  /// write mstatus leave the block.
  auto require_states(reg_t const states) -> void {
    required_states_ |= static_cast<uint32_t>(states);
  }
  /// The block contains an instruction that is illegal if frm is reserved. It
  /// is then interpreted: the block function checks frm once, when it is
  /// entered, and compiled code never writes a reserved frm (access_csr()).
  auto require_legal_frm() -> void { requires_legal_frm_ = true; }

  /// The conditions under which the block has to be interpreted, for
  /// finalize(): a required state is off, or frm is reserved but has to be
  /// legal
  [[nodiscard]] auto refusals() const -> std::vector<gcc_jit_rvalue *>;

  /// Guest register x@a reg (a cached local). Writes to x0 are discarded.
  [[nodiscard]] auto reg_lval(unsigned const reg) -> gcc_jit_lvalue * {
    if (reg == zero) {
      return gcc_jit_function_new_temp(function, nullptr,
                                       parent->types.reg_type);
    }
    return state_cache.local(&guest_state().registers[reg],
                             parent->types.reg_type, parent->types.reg_ptr_type,
                             true);
  }

  /// Value of guest register x@a reg; x0 is the constant 0
  [[nodiscard]] auto reg_rval(unsigned const reg) -> gcc_jit_rvalue * {
    if (reg == zero) {
      return imm_rval(0, false);
    }
    return gcc_jit_lvalue_as_rvalue(
        state_cache.local(&guest_state().registers[reg], parent->types.reg_type,
                          parent->types.reg_ptr_type, false));
  }

  /// The same, as signed integer if @a is_signed
  [[nodiscard]] auto cond_signed_reg_rval(unsigned const reg,
                                          bool const is_signed)
      -> gcc_jit_rvalue * {
    auto *rval = reg_rval(reg);
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  /// Guest register f@a reg (a cached local). It is a double, whatever the
  /// register contains, so that it stays in the FP registers of the host.
  [[nodiscard]] auto freg_lval(unsigned reg) -> gcc_jit_lvalue *;
  /// Value of guest register f@a reg, as double
  [[nodiscard]] auto freg_rval(unsigned reg) -> gcc_jit_rvalue *;

  /// Call @a call, which accesses @a used of the guest registers in memory, at
  /// the end of @a block: they are written back before and reloaded after it.
  /// Its result is assigned to @a result, if there is one.
  auto add_call_with_registers(gcc_jit_block *block, gcc_jit_rvalue *call,
                               GuestRegisters used,
                               gcc_jit_lvalue *result = nullptr) -> void;

  /// Value of @a csr. It is not cached: every use reads it from memory.
  [[nodiscard]] auto csr_rval(unsigned const csr) const -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(csr_lval(csr));
  }

  /// @name Instruction translation
  /// The TranslatorBackend interface (isa/translator.hpp): each translate_*()
  /// records one instruction. Call them only if enabled is true.
  ///@{
  auto translate_nop(CPU &cpu, reg_t pc_increment) -> void;
  auto translate_op(CPU &cpu, Op op, uint32_t rs1, uint32_t rs2, uint32_t rd,
                    reg_t pc_increment) -> void;
  auto translate_op_imm(CPU &cpu, Op op, uint32_t rs1, reg_t imm, uint32_t rd,
                        reg_t pc_increment) -> void;
  auto translate_set(CPU &cpu, Cmp cmp, uint32_t rs1, uint32_t rs2, uint32_t rd,
                     reg_t pc_increment) -> void;
  auto translate_set_imm(CPU &cpu, Cmp cmp, uint32_t rs1, reg_t imm,
                         uint32_t rd, reg_t pc_increment) -> void;
  auto translate_assign(CPU &cpu, uint32_t rd, reg_t value, reg_t pc_increment)
      -> void;
  auto translate_load(CPU &cpu, uint32_t rd, uint32_t rs1, reg_t offset,
                      size_t n_bytes, reg_t pc_increment, bool is_signed,
                      bool direct) -> void;
  auto translate_store(CPU &cpu, uint32_t rs2, uint32_t rs1, reg_t offset,
                       size_t n_bytes, reg_t pc_increment, bool direct) -> void;
  /// @name Atomic instructions that accessed plain memory this time
  /// For all other addresses, they leave the block. False: not translated, as
  /// the interpreter would run the code of the instruction hook again.
  ///@{
  auto translate_amo(CPU &cpu, AmoOp op, uint32_t rd, uint32_t rs1,
                     uint32_t rs2, size_t n_bytes, reg_t pc_increment) -> bool;
  auto translate_lr(CPU &cpu, uint32_t rd, uint32_t rs1, size_t n_bytes,
                    reg_t pc_increment) -> bool;
  auto translate_sc(CPU &cpu, uint32_t rd, uint32_t rs1, uint32_t rs2,
                    size_t n_bytes, reg_t pc_increment) -> bool;
  ///@}
  /// Load or store of a floating-point register. @a slow_path executes it
  /// through the MMU (memory mapped devices, access faults). @a direct: this
  /// time, it accessed plain memory.
  auto translate_fp_load(CPU &cpu, uint32_t rd, uint32_t rs1, reg_t offset,
                         size_t n_bytes, reg_t pc_increment, FpAccess slow_path,
                         bool direct) -> void;
  auto translate_fp_store(CPU &cpu, uint32_t rs2, uint32_t rs1, reg_t offset,
                          size_t n_bytes, reg_t pc_increment,
                          FpAccess slow_path, bool direct) -> void;
  /// Copy the low @a n_bytes of x register @a rs1 to f register @a rd,
  /// NaN-boxed
  auto translate_move_x_to_f(CPU &cpu, uint32_t rd, uint32_t rs1,
                             size_t n_bytes, reg_t pc_increment) -> void;
  /// Copy the low @a n_bytes of f register @a rs1 to x register @a rd, sign
  /// extended
  auto translate_move_f_to_x(CPU &cpu, uint32_t rd, uint32_t rs1,
                             size_t n_bytes, reg_t pc_increment) -> void;
  /// fsgnj, fsgnjn or fsgnjx of f registers with @a n_bytes wide values
  auto translate_fp_sign(CPU &cpu, SignOp op, uint32_t rd, uint32_t rs1,
                         uint32_t rs2, size_t n_bytes, reg_t pc_increment)
      -> void;
  auto translate_csr(CPU &cpu, reg_t op_bits, reg_t src, reg_t csr, uint32_t rd)
      -> void;
  auto translate_branch(CPU &cpu, Cmp cmp, uint32_t rs1, uint32_t rs2,
                        reg_t taken_offset, reg_t not_taken_offset,
                        bool recorded_taken) -> void;
  auto translate_jal(CPU &cpu, uint32_t rd, reg_t simm, reg_t pc_increment)
      -> void;
  auto translate_jalr(CPU &cpu, uint32_t rd, uint32_t rs1, reg_t simm,
                      reg_t pc_increment) -> void;
  /// An instruction that always traps: a call of take_instruction_trap()
  auto translate_trap(CPU &cpu, reg_t cause, reg_t tval) -> void;
  auto translate_mret(CPU &cpu) -> void;
  /// A call of F(&cpu, args...) through a constant function pointer
  /// (wrapper.hpp), which uses @a registers. If F returns false, the
  /// instruction traps (see gccjit::PointerCall).
  template <auto F, typename... Args>
  auto translate_call(CPU &cpu, char const *name, reg_t pc_increment,
                      GuestRegisters registers, Args const... args) -> void;
  /// The same for an F that reads CPU::instruction_count
  template <auto F, typename... Args>
  auto translate_counter_call(CPU &cpu, char const *name, reg_t pc_increment,
                              GuestRegisters registers, Args const... args)
      -> void;
  /// rd = F(&cpu, operands...), where F takes and returns the values of
  /// registers and does not access the ones in the CPU
  template <auto F, typename Rd, typename... Operands>
  auto translate_value_call(CPU &cpu, char const *name, reg_t pc_increment,
                            Rd rd, Operands... operands) -> void;
  ///@}

private:
#ifdef PRINT_RW
  // Trace that the instruction that starts with block reads the x registers
  // sources, and writes rd. x0 stands for no register.
  auto trace_registers(gcc_jit_block *block,
                       std::initializer_list<reg_t> sources, reg_t rd) -> void;
#endif

  // Guest state at address, in memory
  [[nodiscard]] auto state_lval(gcc_jit_type *ptr_type, void *address) const
      -> gcc_jit_lvalue *;
  // A CSR, in memory
  [[nodiscard]] auto csr_lval(unsigned csr) const -> gcc_jit_lvalue *;
  // The LR/SC reservation, in memory
  [[nodiscard]] auto reservation_valid_lval() const -> gcc_jit_lvalue *;
  [[nodiscard]] auto reservation_address_lval() const -> gcc_jit_lvalue *;

  // Parts of translate_op()
  auto translate_binary(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                        Op op, reg_t pc_increment) -> void;
  // Word operations (RV64 *w): of rs1 and rs2, or with use_imm of rs1 and imm
  auto translate_word(CPU &cpu, Op op, uint32_t rs1, uint32_t rs2, reg_t imm,
                      bool use_imm, uint32_t rd, reg_t pc_increment) -> void;
  // word: on the low 32 bits, sign extended result (RV64 *w)
  auto translate_div(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                     gcc_jit_binary_op op, bool is_signed, bool word) -> void;
  auto translate_mulh(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                      bool signed_rs1, bool signed_rs2) -> void;

  // rd = value of n_bytes, sign extended (nothing for x0)
  auto assign_sign_extended(gcc_jit_block *block, uint32_t rd,
                            gcc_jit_rvalue *value, size_t n_bytes) -> void;
  // The operation of an AMO on values of n_bytes, at the end of block, which
  // becomes the block after it
  auto amo_result(gcc_jit_block *&block, AmoOp op, size_t n_bytes,
                  gcc_jit_rvalue *old, gcc_jit_rvalue *src) const
      -> gcc_jit_rvalue *;

  // Contents of f register reg, as integer (freg_t)
  [[nodiscard]] auto freg_contents(unsigned reg) -> gcc_jit_rvalue *;
  // Assign contents (freg_t) to f register reg
  auto write_freg(gcc_jit_block *block, unsigned reg, gcc_jit_rvalue *contents)
      -> void;
  // The value of n_bytes (unsigned) in f register reg: the canonical NaN if it
  // is not NaN-boxed
  [[nodiscard]] auto freg_value(unsigned reg, size_t n_bytes)
      -> gcc_jit_rvalue *;
  // A value of n_bytes (unsigned) as f register contents, i.e. NaN-boxed
  [[nodiscard]] auto to_freg(gcc_jit_rvalue *value, size_t n_bytes) const
      -> gcc_jit_rvalue *;
  // The slow path of an FP load or store: call slow_path, then join
  auto call_fp_access(CPU &cpu, MemoryAccess const &access, FpAccess slow_path,
                      uint32_t freg, bool is_load) -> void;

  // See require_states(). The masks fit into 32 bits.
  uint32_t required_states_ = 0;
  bool requires_legal_frm_ = false; // See require_legal_frm()
};

#ifdef PRINT_RW
/// The x register of an operand or result, x0 if it is none
constexpr auto traced_register(XReg const reg) -> reg_t { return reg.n; }
/// Not traced
constexpr auto traced_register(FReg /*reg*/) -> reg_t { return zero; }
/// An immediate
constexpr auto traced_register(reg_t /*value*/) -> reg_t { return zero; }
#endif

/// The value of an operand of translate_value_call()
inline auto operand_rval(BlockTranslator &jit, FReg const reg)
    -> gcc_jit_rvalue * {
  return jit.freg_rval(static_cast<unsigned>(reg.n));
}
/// The value of an operand of translate_value_call()
inline auto operand_rval(BlockTranslator &jit, XReg const reg)
    -> gcc_jit_rvalue * {
  return jit.reg_rval(static_cast<unsigned>(reg.n));
}
/// The value of an operand of translate_value_call()
inline auto operand_rval(BlockTranslator const &jit, reg_t const value)
    -> gcc_jit_rvalue * {
  return jit.imm_rval(value, false);
}
/// The register for its result
inline auto result_lval(BlockTranslator &jit, FReg const reg)
    -> gcc_jit_lvalue * {
  return jit.freg_lval(static_cast<unsigned>(reg.n));
}
/// The register for its result
inline auto result_lval(BlockTranslator &jit, XReg const reg)
    -> gcc_jit_lvalue * {
  return jit.reg_lval(static_cast<unsigned>(reg.n));
}

template <auto F, typename Rd, typename... Operands>
auto BlockTranslator::translate_value_call(CPU &cpu, char const *const name,
                                           reg_t const pc_increment, Rd rd,
                                           Operands... operands) -> void {
  [this, &cpu, name, pc_increment, rd,
   operands...]<typename Result, typename... Args>(
      Result (*const callee)(CPU *, Args...)) -> void {
    static_assert(sizeof...(Args) == sizeof...(Operands),
                  "Invalid number of operands");
    auto *const jit_block = prelude(name);
#ifdef PRINT_RW
    trace_registers(jit_block, {traced_register(operands)...},
                    traced_register(rd));
#endif
    auto param_types = std::array<gcc_jit_type *, sizeof...(Args) + 1>{
        gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID_PTR),
        gccjit::JITType<Args>::get(context)...};
    auto *const function_type = gcc_jit_context_new_function_ptr_type(
        context, nullptr, gccjit::JITType<Result>::get(context),
        param_types.size(), param_types.data(), 0);
    auto *const function_ptr = gcc_jit_context_new_rvalue_from_ptr(
        context, function_type,
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        reinterpret_cast<void *>(callee));
    auto args = std::array<gcc_jit_rvalue *, sizeof...(Args) + 1>{
        gcc_jit_context_new_rvalue_from_ptr(context, param_types[0], &cpu),
        operand_rval(*this, operands)...};
    gcc_jit_block_add_assignment(
        jit_block, nullptr, result_lval(*this, rd),
        gcc_jit_context_new_call_through_ptr(context, nullptr, function_ptr,
                                             args.size(), args.data()));
    postlude_rel(cpu, jit_block, pc_increment);
  }(F);
}

template <auto F, typename... Args>
auto BlockTranslator::translate_call(CPU &cpu, char const *const name,
                                     reg_t const pc_increment,
                                     GuestRegisters const registers,
                                     Args const... args) -> void {
  gccjit::PointerCall<F>::template jit_add<false>(
      *this, cpu, name, pc_increment, registers, args...);
}

template <auto F, typename... Args>
auto BlockTranslator::translate_counter_call(CPU &cpu, char const *const name,
                                             reg_t const pc_increment,
                                             GuestRegisters const registers,
                                             Args const... args) -> void {
  gccjit::PointerCall<F>::template jit_add<true>(*this, cpu, name, pc_increment,
                                                 registers, args...);
}

} // namespace isa

#endif
