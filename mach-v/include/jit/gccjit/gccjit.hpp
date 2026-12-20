/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides relevant structs for JIT compilation and
 * execution of translated instructions.
 */

#pragma once

#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <chrono>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <jit/gccjit/names.hpp>
#include <jit/gccjit/parent.hpp>
#include <jit/gccjit/state_cache.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <print>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>
#ifdef INTERPRETED
#include <jit/translator.hpp>
#endif

namespace gccjit {

static constexpr auto block_vector_reserve = 20;

#ifndef INTERPRETED
// Entries of the blocks of the batch being finalized that will be compiled:
// PC -> block function. Exits to them become direct (tail) calls.
using BatchTargets = std::unordered_map<reg_t, gcc_jit_function *>;
#endif

#ifdef INTERPRETED
// The generated performance model hook (perf::on) names the translator
// gccjit::GCCJIT in the interpreter build too
using GCCJIT = NullTranslator;
#else
class GCCJIT {
private:
  gcc_jit_block *return_block_ = nullptr;
  CPU *cpu_;
  // Only set during finalize()
  BatchTargets const *batch_targets_ = nullptr;

  auto tb_end_block(gcc_jit_block *block) const -> void;

  // Create the block function, on the first translated instruction
  auto init() -> void;

  // The ends of an exit, after the cached state was written back
  // (StateCache::store_block()):
  // Add the instruction count, then tail call call
  auto make_call_block(gcc_jit_rvalue *call) -> gcc_jit_block *;
  // Add the instruction count, then return (shared by the function)
  auto get_return_block() -> gcc_jit_block *;

  // Exit to pc: stores it to cpu.pc, writes back the cached state, then calls
  // the block function that has an entry at pc (compiled, in the same batch,
  // or later through the entry table), else returns
  auto get_exit_block(reg_t pc) -> gcc_jit_block *;
  // The part of get_exit_block() after the stores: call or return
  auto exit_target(reg_t pc) -> gcc_jit_block *;

  // Exit to pc (cpu.pc and the cached state stored): call the function in its
  // entry table slot if
  // there is one, else return. All such exits of the function share one
  // lookup (chain_block_), only the PC (chain_pc_) differs.
  auto get_table_exit(gcc_jit_rvalue *pc) -> gcc_jit_block *;
  gcc_jit_block *chain_block_ = nullptr;
  gcc_jit_lvalue *chain_pc_ = nullptr;
  // Function pointer type of block functions (created on first use, in the
  // batch context)
  auto block_fn_type() -> gcc_jit_type *;
  gcc_jit_type *block_fn_type_ = nullptr;

  // Jump to the instruction at pc if it is in this function, else exit to it
  auto get_jump_target(reg_t pc) -> gcc_jit_block *;

  // End a branch: jump to the taken or the not taken target
  auto end_branch(BlockInfo const &block_info) -> void;

public:
  /// Tag type to construct a JIT that records no translations.
  struct DisabledTag {};

  // If false, translate_* must not be called. Used to interpret known (but
  // not yet compiled) blocks without recording them again.
  bool enabled = true;
  // Number of following instructions a handler may still execute directly
  // (threaded dispatch, see decoder.cpp) instead of returning to the main
  // loop, as long as they belong to block dispatch_block. Only nonzero while
  // a disabled JIT interprets a known block.
  size_t dispatch_budget = 0;
  size_t dispatch_block = 0;
  bool initialized = false;
  bool done = false;
  bool last_rel = false;
  reg_t last_rel_next_pc = 0;

  JITParent const *parent;
  // Exported entry of a compiled block (see make_wrapper())
  std::string name;
  // The block function itself, internal to its batch context
  std::string internal_name;
  size_t index;

  std::vector<BlockInfo> block_vector;

  gcc_jit_param *pc_param = nullptr;
  gcc_jit_context *context = nullptr;
  gcc_jit_function *function = nullptr;
  gcc_jit_block *jump_block = nullptr;
  gcc_jit_lvalue *icount = nullptr;
  // __builtin_expect, in the batch context
  gcc_jit_function *builtin_expect = nullptr;
  // Simulator state kept in locals of the block function (loaded on entry,
  // written back on every exit), see state_cache.hpp
  StateCache state_cache;

  /**
   * @brief Instrumentation of translated code: emits code at the start of an
   * instruction's block, before its semantics, so it sees the state before the
   * instruction executes (used by the performance model, perf::arm_jit()).
   * context is passed through unchanged. The code may create blocks of its
   * own: the hook returns the block the instruction continues in (block if it
   * created none). block stays the instruction's entry (jump target).
   */
  using InstructionHook = auto (*)(void *context, GCCJIT &jit, CPU &cpu,
                                   gcc_jit_block *block, Instruction insn,
                                   reg_t pc) -> gcc_jit_block *;

  /**
   * @brief Runs hook in prelude() of the next translated instruction. Called
   * while that instruction is executed (before its translate_*() call).
   */
  auto arm_instruction_hook(InstructionHook const hook,
                            void *const hook_context, Instruction const insn,
                            reg_t const pc) -> void {
    hook_ = hook;
    hook_context_ = hook_context;
    hook_insn_ = insn;
    hook_pc_ = pc;
  }

  GCCJIT() = delete;
  GCCJIT(GCCJIT const &) = delete;
  auto operator=(GCCJIT const &) -> GCCJIT & = delete;
  GCCJIT(GCCJIT &&) = default;
  auto operator=(GCCJIT &&) -> GCCJIT & = default;
  ~GCCJIT() = default;

  /**
   * @brief A block that is recorded into @a batch_context, a child context of
   * the parent that holds many blocks and is compiled at once.
   */
  GCCJIT(size_t index, JITParent const *parent, CPU *cpu,
         gcc_jit_context *batch_context);

  explicit GCCJIT([[maybe_unused]] DisabledTag tag)
      : cpu_(nullptr), enabled(false), parent(nullptr), index(0) {}

  /**
   * @brief Terminate all blocks of the function, including chaining to other
   * (compiled) translation blocks and to @a targets of the same batch. Reads
   * the PC target map and the translation block vector, so it has to run on
   * the execution thread. The function can only be entered at @a entries
   * (PCs of its instructions); at any other PC it returns at once.
   */
  auto finalize(BatchTargets const &targets, std::span<reg_t const> entries)
      -> void;

  /**
   * @brief Export the (finalized) block as name, a wrapper of the internal
   * block function. Blocks without a wrapper are not referenced, so GCC drops
   * them without compiling them.
   */
  auto make_wrapper() const -> void;

  /**
   * @brief Move a JIT that has not recorded anything yet to another batch.
   */
  auto rebind(gcc_jit_context *batch_context) -> void;

  // Guest registers live in locals of the block function (state_cache).
  // Writes to x0 go to a discarded local.
  [[nodiscard]] auto reg_lval(unsigned const reg) -> gcc_jit_lvalue * {
    if (reg == zero) {
      return gcc_jit_function_new_temp(function, nullptr,
                                       parent->types.reg_type);
    }
    return state_cache.local(&cpu_->registers[reg], parent->types.reg_type,
                             parent->types.reg_ptr_type, true);
  }

  // x0 is the constant 0
  [[nodiscard]] auto reg_rval(unsigned const reg) -> gcc_jit_rvalue * {
    if (reg == zero) {
      return imm_rval(0, false);
    }
    return gcc_jit_lvalue_as_rvalue(
        state_cache.local(&cpu_->registers[reg], parent->types.reg_type,
                          parent->types.reg_ptr_type, false));
  }

  /**
   * @brief Calls call (a function that may read or write the guest registers
   * in memory) at the end of block: the cached registers are written back
   * before and reloaded after it. Returns the block that follows the call.
   */
  auto add_call_with_registers(gcc_jit_block *block, gcc_jit_rvalue *call)
      -> gcc_jit_block *;

  [[nodiscard]] constexpr auto csr_lval(unsigned const csr) const
      -> gcc_jit_lvalue * {
    auto *index_rval = gcc_jit_context_new_rvalue_from_long(
        context, parent->types.reg_type, csr);
    return gcc_jit_context_new_array_access(context, nullptr,
                                            parent->csrs_ptr_rval, index_rval);
  }

  [[nodiscard]] constexpr auto csr_rval(unsigned const csr) const
      -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(csr_lval(csr));
  }

  [[nodiscard]] auto cond_signed_reg_rval(unsigned const reg,
                                          bool const is_signed)
      -> gcc_jit_rvalue * {
    auto *rval = reg_rval(reg);
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  [[nodiscard]] constexpr auto to_64_t(gcc_jit_rvalue *rval,
                                       bool const is_signed) const
      -> gcc_jit_rvalue * {
    return is_signed ? gcc_jit_context_new_cast(context, nullptr, rval,
                                                parent->types.i64_type)
                     : gcc_jit_context_new_cast(context, nullptr, rval,
                                                parent->types.u64_type);
  }

  [[nodiscard]] constexpr auto
  to_signed_reg_t_bitcast(gcc_jit_rvalue *rval) const -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, nullptr, rval,
                                       parent->types.signed_reg_type);
  }

  [[nodiscard]] constexpr auto to_reg_t_bitcast(gcc_jit_rvalue *rval) const
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_bitcast(context, nullptr, rval,
                                       parent->types.reg_type);
  }

  [[nodiscard]] constexpr auto to_reg_t(gcc_jit_rvalue *rval) const
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_cast(context, nullptr, rval,
                                    parent->types.reg_type);
  }

  [[nodiscard]] constexpr auto to_cond_signed_reg_t(gcc_jit_rvalue *rval,
                                                    bool const is_signed) const
      -> gcc_jit_rvalue * {
    return is_signed ? gcc_jit_context_new_cast(context, nullptr, rval,
                                                parent->types.signed_reg_type)
                     : gcc_jit_context_new_cast(context, nullptr, rval,
                                                parent->types.reg_type);
  }

  [[nodiscard]] constexpr auto to_signed_reg_t(gcc_jit_rvalue *rval) const
      -> gcc_jit_rvalue * {
    return gcc_jit_context_new_cast(context, nullptr, rval,
                                    parent->types.signed_reg_type);
  }

  /// A 32 bit integer, sign extended to a register
  [[nodiscard]] constexpr auto sign_extend_word(gcc_jit_rvalue *rval) const
      -> gcc_jit_rvalue * {
    auto *const word = gcc_jit_context_new_cast(context, nullptr, rval,
                                                parent->types.i32_type);
    return to_reg_t(to_signed_reg_t(word));
  }

  [[nodiscard]] constexpr auto cond_signed_reg_t(bool const is_signed) const
      -> gcc_jit_type * {
    return is_signed ? parent->types.signed_reg_type : parent->types.reg_type;
  }

  [[nodiscard]] constexpr auto imm_rval(reg_t const imm,
                                        bool const is_signed) const
      -> gcc_jit_rvalue * {
    // TODO: not all rvals are reg_t, could do with more specialization
    auto *rval = gcc_jit_context_new_rvalue_from_long(
        context, parent->types.reg_type, static_cast<long>(imm));
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  // --- Instruction translation (TranslatorBackend, jit/translator.hpp) ---

  // Each translate_* function records one instruction. Call them only if
  // enabled is true (the shape helpers in instructions_common.hpp check it).
  auto end_block() -> void { done = true; }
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
                      size_t n_bytes, reg_t pc_increment, bool is_signed)
      -> void;
  auto translate_store(CPU &cpu, uint32_t rs2, uint32_t rs1, reg_t offset,
                       size_t n_bytes, reg_t pc_increment) -> void;
  auto translate_branch(CPU &cpu, Cmp cmp, uint32_t rs1, uint32_t rs2,
                        reg_t taken_offset, reg_t not_taken_offset,
                        bool recorded_taken) -> void;
  auto translate_jal(CPU &cpu, uint32_t rd, reg_t simm, reg_t pc_increment)
      -> void;
  auto translate_jalr(CPU &cpu, uint32_t rd, uint32_t rs1, reg_t simm,
                      reg_t pc_increment) -> void;
  auto translate_ecall(CPU &cpu, uint32_t xtvec_csr, uint32_t xcause_csr,
                       reg_t code) -> void;
  auto translate_csr_jump(CPU &cpu, uint32_t csr) -> void;
  auto translate_csr(CPU &cpu, reg_t op_bits, reg_t src, reg_t csr, uint32_t rd)
      -> void;
  // A call of F(&cpu, args...) through a constant function pointer (defined
  // in wrapper.hpp)
  template <auto F, typename... Args>
  auto translate_call(CPU &cpu, char const *name, reg_t pc_increment,
                      Args const... args) -> void;

  // Helpers

  auto prelude(char const *block_name) -> gcc_jit_block *;

  auto postlude_rel(CPU &cpu, gcc_jit_block *block, reg_t pc_increment,
                    gcc_jit_block *exit_block = nullptr) -> void;

  [[nodiscard]] auto mem_type(size_t n_bytes, bool is_signed) const
      -> gcc_jit_type *;

  [[nodiscard]] auto mem_ptr_type(size_t n_bytes, bool is_signed) const
      -> gcc_jit_type *;

  [[nodiscard]] auto direct_mem_lval(gcc_jit_rvalue *address, size_t n_bytes,
                                     bool is_signed) const -> gcc_jit_lvalue *;

  // indirect_target: see BlockInfo
  auto postlude_abs(CPU &cpu, gcc_jit_block *block,
                    gcc_jit_rvalue *indirect_target = nullptr) -> void;

  auto postlude_branch(CPU &cpu, gcc_jit_block *block, gcc_jit_rvalue *taken,
                       reg_t pc_taken, reg_t pc_not_taken) -> void;

#ifdef PRINT_RW
  // Register and memory access trace (print_rw.cpp)
  auto print_write(gcc_jit_block *block, unsigned rd) -> void;

  auto print_read_two(gcc_jit_block *block, unsigned rs1, unsigned rs2) -> void;

  auto print_read_one(gcc_jit_block *block, unsigned reg) -> void;

  auto print_read_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                      gcc_jit_rvalue *mem_addr) const -> void;

  auto print_write_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                       gcc_jit_rvalue *mem_addr) const -> void;

  auto print_dash(gcc_jit_block *block) const -> void;
#endif

private:
  // Armed instruction hook (arm_instruction_hook()), nullptr: none
  InstructionHook hook_ = nullptr;
  void *hook_context_ = nullptr;
  Instruction hook_insn_ = 0;
  reg_t hook_pc_ = 0;
  // Entry block of the instruction being translated if its hook code ended in
  // another block, which prelude() returned (see head_of())
  gcc_jit_block *head_ = nullptr;

  // Entry block (jump target) of the instruction that ends in block, for
  // postlude_*(): head_ if the hook code created blocks, else block
  auto head_of(gcc_jit_block *block) -> gcc_jit_block *;

  // Common part of postlude_*(): the instruction count increment (and trace)
  // at the end of info.exit_block, and info.block as the block of cpu.pc
  auto record_instruction(CPU &cpu, BlockInfo info) -> void;

  // Parts of translate_op() and translate_csr()
  auto translate_binary(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                        Op op, reg_t pc_increment) -> void;
  // word: on the low 32 bits, sign extended result (RV64 *w)
  auto translate_div(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                     gcc_jit_binary_op op, bool is_signed, bool word) -> void;
  // Word operations (RV64 *w): of rs1 and rs2, or with use_imm of rs1 and imm
  auto translate_word(CPU &cpu, Op op, uint32_t rs1, uint32_t rs2, reg_t imm,
                      bool use_imm, uint32_t rd, reg_t pc_increment) -> void;
  auto translate_mulh(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                      bool signed_rs1, bool signed_rs2) -> void;
  auto translate_csrrw(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd) -> void;
  auto translate_csrrs(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd) -> void;
  auto translate_csrrc(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd) -> void;
  auto translate_csrrwi(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void;
  auto translate_csrrsi(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void;
  auto translate_csrrci(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void;
};
#endif
} // namespace gccjit