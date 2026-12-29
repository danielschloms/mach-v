/**
 * @file
 * @author Daniel Schloms
 * @brief gccjit::GCCJIT, the translator that records guest instructions into
 * a libgccjit block function.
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
#include <initializer_list>
#include <isa/traits.hpp>
#include <jit/gccjit/names.hpp>
#include <jit/gccjit/parent.hpp>
#include <jit/gccjit/state_cache.hpp>
#include <jit/guest_registers.hpp>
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

/// Initial capacity of GCCJIT::block_vector
static constexpr auto block_vector_reserve = 20;

#ifndef INTERPRETED
/// Entry PC -> block function, of the blocks compiled in the batch being
/// finalized. Exits to them become direct tail calls.
using BatchTargets = std::unordered_map<reg_t, gcc_jit_function *>;
#endif

#ifdef INTERPRETED
/// The interpreter build has no translator. The name stays for the generated
/// performance model hook (perf::on).
using GCCJIT = NullTranslator;
#else
/**
 * @brief Records one translation block: the guest instructions executed from
 * its first PC become one libgccjit function of a batch context.
 *
 * The instruction handlers call translate_*() (the TranslatorBackend interface,
 * jit/translator.hpp) while they execute. finalize() then links the
 * instructions and the exits, and make_wrapper() exports the function.
 */
class GCCJIT {
private:
  gcc_jit_block *return_block_ = nullptr;
  CPU *cpu_;
  // Only set during finalize()
  BatchTargets const *batch_targets_ = nullptr;

  auto tb_end_block(gcc_jit_block *block) const -> void;

  // Create the block function, on the first translated instruction
  auto init() -> void;

  // The ends of an exit, after the cached state was written back:
  // add the instruction count, then tail call call
  auto make_call_block(gcc_jit_rvalue *call) -> gcc_jit_block *;
  // Add the instruction count, then return (shared by the function)
  auto get_return_block() -> gcc_jit_block *;

  // Exit to pc: stores it to cpu.pc, writes back the cached state, then calls
  // the block function that has an entry at pc (compiled, in the same batch,
  // or later through the entry table), else returns
  auto get_exit_block(reg_t pc) -> gcc_jit_block *;
  // The part of get_exit_block() after the stores: call or return
  auto exit_target(reg_t pc) -> gcc_jit_block *;

  // All exits of get_leave_exit() share leave_block_ and differ only in
  // leave_pc_
  gcc_jit_block *leave_block_ = nullptr;
  gcc_jit_lvalue *leave_pc_ = nullptr;

  // See require_legal_frm()
  bool requires_legal_frm_ = false;
  // The PC to enter the block function at, or one without an entry if frm is
  // reserved but has to be legal, or a required state is off
  [[nodiscard]] auto entry_pc() const -> gcc_jit_rvalue *;

  // Exit to pc (cpu.pc and the cached state stored): call the function in its
  // entry table slot if there is one, else return. All such exits share one
  // lookup (chain_block_) and differ only in chain_pc_.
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

  /// If false, translate_*() must not be called. A disabled JIT interprets a
  /// known (not yet compiled) block without recording it again.
  bool enabled = true;
  /// While a disabled JIT interprets a known block: how many following
  /// instructions of block dispatch_block a handler may still execute directly
  /// (threaded dispatch, see decoder/dispatch.hpp) instead of returning to the
  /// run loop
  size_t dispatch_budget = 0;
  size_t dispatch_block = 0; ///< See dispatch_budget
  bool initialized = false;  ///< The block function exists (first prelude())
  bool done = false;         ///< end_block() was called
  /// The last instruction continues at a known PC (last_rel_next_pc)
  bool last_rel = false;
  reg_t last_rel_next_pc = 0; ///< See last_rel

  JITParent const *parent; ///< Shared types, functions and globals
  std::string name; ///< Exported entry of the compiled block (make_wrapper())
  /// The block function itself, internal to its batch context
  std::string internal_name;
  size_t index; ///< Index of this block, the value in CPU::pc_target_map

  /// The recorded instructions, in order
  std::vector<BlockInfo> block_vector;

  gcc_jit_param *pc_param = nullptr;    ///< The PC to enter the block at
  gcc_jit_context *context = nullptr;   ///< The batch context
  gcc_jit_function *function = nullptr; ///< The block function
  /// Entry block: loads the cached state, then switches on pc_param
  gcc_jit_block *jump_block = nullptr;
  gcc_jit_lvalue *icount = nullptr; ///< Executed instructions (a local)
  /// Guest state kept in locals (loaded on entry, written back on exits)
  StateCache state_cache;

  /**
   * @brief Instrumentation (used by the performance model, perf::arm_jit()):
   * emits code at the start of an instruction, before its semantics.
   *
   * It may create blocks and returns the one the instruction continues in
   * (block if it created none). block stays the instruction's jump target.
   */
  using InstructionHook = auto (*)(void *context, GCCJIT &jit, CPU &cpu,
                                   gcc_jit_block *block, isa::Insn insn,
                                   reg_t pc) -> gcc_jit_block *;

  /// Run hook in prelude() of the next translated instruction. Call it while
  /// executing that instruction, before its translate_*() call.
  auto arm_instruction_hook(InstructionHook const hook,
                            void *const hook_context, isa::Insn const insn,
                            reg_t const pc) -> void {
    hook_ = hook;
    hook_context_ = hook_context;
    hook_insn_ = insn;
    hook_pc_ = pc;
    instrumented_ = true;
  }

  /// @name Movable, not copyable
  ///@{
  GCCJIT() = delete;
  GCCJIT(GCCJIT const &) = delete;
  auto operator=(GCCJIT const &) -> GCCJIT & = delete;
  GCCJIT(GCCJIT &&) = default;
  auto operator=(GCCJIT &&) -> GCCJIT & = default;
  ~GCCJIT() = default;
  ///@}

  /// A block recorded into @a batch_context, a child context of the parent
  /// that holds many blocks and is compiled at once.
  GCCJIT(size_t index, JITParent const *parent, CPU *cpu,
         gcc_jit_context *batch_context);

  /// A disabled JIT, for interpreting without recording
  explicit GCCJIT([[maybe_unused]] DisabledTag tag)
      : cpu_(nullptr), enabled(false), parent(nullptr), index(0) {}

  /**
   * @brief Terminate all blocks of the function, chaining exits to compiled
   * blocks and to @a targets of the same batch.
   *
   * The function can be entered at @a entries only (PCs of its instructions);
   * at any other PC it returns at once. Reads the PC target map, so it runs on
   * the execution thread.
   */
  auto finalize(BatchTargets const &targets, std::span<reg_t const> entries)
      -> void;

  /// Export the finalized block as name, a wrapper of the internal function.
  /// Blocks without a wrapper are unreferenced and GCC does not compile them.
  auto make_wrapper() const -> void;

  /// Move a JIT that has not recorded anything yet to another batch
  auto rebind(gcc_jit_context *batch_context) -> void;

  /// Guest register @a reg (a cached local). Writes to x0 are discarded.
  [[nodiscard]] auto reg_lval(unsigned const reg) -> gcc_jit_lvalue * {
    if (reg == zero) {
      return gcc_jit_function_new_temp(function, nullptr,
                                       parent->types.reg_type);
    }
    return state_cache.local(&cpu_->state.registers[reg],
                             parent->types.reg_type, parent->types.reg_ptr_type,
                             true);
  }

  /// Value of guest register @a reg; x0 is the constant 0
  [[nodiscard]] auto reg_rval(unsigned const reg) -> gcc_jit_rvalue * {
    if (reg == zero) {
      return imm_rval(0, false);
    }
    return gcc_jit_lvalue_as_rvalue(
        state_cache.local(&cpu_->state.registers[reg], parent->types.reg_type,
                          parent->types.reg_ptr_type, false));
  }

  /// Guest register f@a reg (a cached local). It is a double, whatever the
  /// register contains, so that it stays in the FP registers of the host.
  [[nodiscard]] auto freg_lval(unsigned reg) -> gcc_jit_lvalue *;
  /// Value of guest register f@a reg, as double
  [[nodiscard]] auto freg_rval(unsigned reg) -> gcc_jit_rvalue *;
  /// Contents of guest register f@a reg, as integer (freg_t)
  [[nodiscard]] auto freg_contents(unsigned reg) -> gcc_jit_rvalue *;
  /// Assign @a contents (freg_t) to guest register f@a reg
  auto write_freg(gcc_jit_block *block, unsigned reg, gcc_jit_rvalue *contents)
      -> void;

  /// Bring CPU::instruction_count up to date for an instruction that reads it,
  /// at the end of @a block. Otherwise, only the exits of a block do so.
  auto publish_instruction_count(gcc_jit_block *block) -> void;

  /// Call @a call, which accesses @a used of the guest registers in memory, at
  /// the end of @a block: they are written back before and reloaded after it.
  /// Its result is assigned to @a result, if there is one.
  auto add_call_with_registers(gcc_jit_block *block, gcc_jit_rvalue *call,
                               GuestRegisters used,
                               gcc_jit_lvalue *result = nullptr) -> void;

  /// Exit to the run loop before the instruction at @a pc, which the
  /// interpreter then executes
  auto get_leave_exit(reg_t pc) -> gcc_jit_block *;

  /// @name Expression helpers
  /// CSR access, casts between the register types and constants.
  ///@{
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

  /// A constant with the type of a guest register, like most values in
  /// translated code. libgccjit does not mix types, so an operand of another
  /// type is an error there and needs its own constant.
  [[nodiscard]] constexpr auto imm_rval(reg_t const imm,
                                        bool const is_signed) const
      -> gcc_jit_rvalue * {
    auto *rval = gcc_jit_context_new_rvalue_from_long(
        context, parent->types.reg_type, static_cast<long>(imm));
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }
  ///@}

  /// @name Instruction translation
  /// The TranslatorBackend interface (jit/translator.hpp): each translate_*()
  /// records one instruction. Call them only if enabled is true.
  ///@{
  auto end_block() -> void { done = true; } ///< End the block after this one
  /// End the block after this one, and leave it even if the next instruction is
  /// also part of the block: what the block requires is checked again
  auto leave_block() -> void {
    done = true;
    leaves_ = true;
  }
  /// The block contains an instruction that is illegal while one of @a states
  /// (mstatus_fs_mask, mstatus_vs_mask) is off. It is then interpreted: the
  /// block function checks mstatus once, when it is entered. Instructions that
  /// write mstatus leave the block.
  auto require_states(reg_t const states) -> void {
    required_states_ |= static_cast<uint32_t>(states);
  }
  /// The block contains an instruction that is illegal if frm is reserved. It
  /// is then interpreted: the block function checks frm once, when it is
  /// entered, and compiled code never writes a reserved frm
  /// (access_csr()).
  auto require_legal_frm() -> void { requires_legal_frm_ = true; }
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
  auto translate_csr(CPU &cpu, reg_t op_bits, reg_t src, reg_t csr, uint32_t rd)
      -> void;
  /// A call of F(&cpu, args...) through a constant function pointer
  /// (wrapper.hpp), which uses @a registers. If F returns false, the
  /// instruction traps (see PointerCall).
  template <auto F, typename... Args>
  auto translate_call(CPU &cpu, char const *name, reg_t pc_increment,
                      GuestRegisters registers, Args const... args) -> void;
  /// The same for an F that reads CPU::instruction_count
  template <auto F, typename... Args>
  auto translate_counter_call(CPU &cpu, char const *name, reg_t pc_increment,
                              GuestRegisters registers, Args const... args)
      -> void;
  /// rd = F(&cpu, operands...), where F takes and returns the values of
  /// registers and does not access the ones in the CPU (wrapper.hpp)
  template <auto F, typename Rd, typename... Operands>
  auto translate_value_call(CPU &cpu, char const *name, reg_t pc_increment,
                            Rd rd, Operands... operands) -> void;
  ///@}

  /// Start an instruction: a new block (after the armed hook's code, if any)
  auto prelude(char const *block_name) -> gcc_jit_block *;

  /// @name Ending an instruction
  /// rel: continues at pc + @a pc_increment; abs: continues at cpu.pc (with
  /// @a indirect_target, see BlockInfo); branch: at @a pc_taken if @a taken,
  /// else at @a pc_not_taken.
  ///@{
  auto postlude_rel(CPU &cpu, gcc_jit_block *block, reg_t pc_increment,
                    gcc_jit_block *exit_block = nullptr) -> void;

  auto postlude_abs(CPU &cpu, gcc_jit_block *block,
                    gcc_jit_rvalue *indirect_target = nullptr) -> void;

  auto postlude_branch(CPU &cpu, gcc_jit_block *block, gcc_jit_rvalue *taken,
                       reg_t pc_taken, reg_t pc_not_taken) -> void;
  ///@}

  /// Integer type of an @a n_bytes memory access
  [[nodiscard]] auto mem_type(size_t n_bytes, bool is_signed) const
      -> gcc_jit_type *;

  /// Pointer to mem_type()
  [[nodiscard]] auto mem_ptr_type(size_t n_bytes, bool is_signed) const
      -> gcc_jit_type *;

  /// Guest memory at @a address, without the MMU
  [[nodiscard]] auto direct_mem_lval(gcc_jit_rvalue *address, size_t n_bytes,
                                     bool is_signed) const -> gcc_jit_lvalue *;

#ifdef PRINT_RW
  /// Trace the instruction that starts with @a block: it reads @a sources,
  /// whose values are saved here, and writes @a rd. x0 stands for no register.
  /// record_instruction() prints it, i.e. only if the instruction is completed.
  auto trace_registers(gcc_jit_block *block,
                       std::initializer_list<reg_t> sources, reg_t rd) -> void;

  /// Trace the current instruction with what the function it calls adds to
  /// isa::State::reads and isa::State::writes, instead of trace_registers()
  auto trace_call() -> void {
    traced_call_ = true;
    traces_memory_ = true;
  }

  /// Trace a direct access to plain memory at the end of @a block. A write is
  /// traced after it, as the value is read from the memory.
  auto trace_memory(gcc_jit_block *block, gcc_jit_rvalue *address,
                    size_t n_bytes, bool is_write) const -> void;
#endif

private:
#ifdef PRINT_RW
  // The register trace of the current instruction (print_rw.cpp)
  struct TracedRead {
    reg_t reg;
    gcc_jit_lvalue *value;
  };
  std::vector<TracedRead> traced_reads_;
  reg_t traced_rd_ = zero;
  auto print_recorded(gcc_jit_block *block, std::string &trace) const -> void;
  auto print_register(gcc_jit_block *block, char const *format, reg_t reg,
                      gcc_jit_rvalue *value) const -> void;
  auto print_reads(gcc_jit_block *block) -> void;
  auto print_write(gcc_jit_block *block) -> void;
#endif

  // Armed instruction hook (arm_instruction_hook()), nullptr: none
  InstructionHook hook_ = nullptr;
  void *hook_context_ = nullptr;
  isa::Insn hook_insn_ = 0;
  reg_t hook_pc_ = 0;
  bool instrumented_ = false; // Instructions have hooks
  // See leave_block()
  bool leaves_ = false;
#ifdef PRINT_RW
  bool traced_call_ = false; // See trace_call()
  // The current instruction may access memory
  bool traces_memory_ = false;
#endif
  // See require_states(). The masks fit into 32 bits.
  uint32_t required_states_ = 0;
  // Entry block of the instruction being translated if its hook code ended in
  // another block, which prelude() returned (see head_of())
  gcc_jit_block *head_ = nullptr;

  // Entry block (jump target) of the instruction that ends in block, for
  // postlude_*(): head_ if the hook code created blocks, else block
  auto head_of(gcc_jit_block *block) -> gcc_jit_block *;

  // Common part of postlude_*(): the instruction count increment (and trace)
  // at the end of info.exit_block, and info.block as the block of cpu.pc
  auto record_instruction(CPU &cpu, BlockInfo info) -> void;

  // The blocks of a load or store. block continues in the fast path (direct
  // access to plain memory) or in slow (through the MMU), both end in join.
  struct MemoryAccess {
    gcc_jit_block *block;
    gcc_jit_block *slow;
    gcc_jit_block *join;
    gcc_jit_rvalue *address;
  };

  // End access.block with the check that the address is aligned, else the slow
  // path (an access fault). Returns the access with the block after it.
  [[nodiscard]] auto check_alignment(MemoryAccess const &access,
                                     size_t n_bytes) const -> MemoryAccess;
  // rd = value of n_bytes, sign extended (nothing for x0)
  auto assign_sign_extended(gcc_jit_block *block, uint32_t rd,
                            gcc_jit_rvalue *value, size_t n_bytes) -> void;
  // The operation of an AMO on values of n_bytes, at the end of block, which
  // becomes the block after it
  auto amo_result(gcc_jit_block *&block, AmoOp op, size_t n_bytes,
                  gcc_jit_rvalue *old, gcc_jit_rvalue *src) const
      -> gcc_jit_rvalue *;
  // Start a load or store at rs1 + offset, up to the choice of the path
  auto begin_memory_access(std::string const &name, uint32_t rs1, reg_t offset)
      -> MemoryAccess;
  // End access.block with that choice. Returns the block of the fast path,
  // nullptr if there is none (no such memory).
  auto direct_read_block(MemoryAccess const &access, size_t n_bytes) const
      -> gcc_jit_block *;
  auto direct_write_block(MemoryAccess const &access, size_t n_bytes) const
      -> gcc_jit_block *;

  // The slow path of a load or store at pc that accessed plain memory when it
  // was recorded (direct): leave the block, instead of a call of the MMU, which
  // costs compile time and host registers. False: not possible.
  auto leave_in_slow_path(MemoryAccess const &access, reg_t pc, bool direct)
      -> bool;
  // End the slow path of a load or store at pc with success, the result of the
  // MMU: if false, leave the block, and the interpreter repeats the access and
  // takes the trap. Returns the block after a successful access.
  auto end_slow_path(MemoryAccess const &access, reg_t pc,
                     gcc_jit_rvalue *success) -> gcc_jit_block *;

  // The value of n_bytes (unsigned) in f register reg: the canonical NaN if it
  // is not NaN-boxed
  [[nodiscard]] auto freg_value(unsigned reg, size_t n_bytes)
      -> gcc_jit_rvalue *;
  // A value of n_bytes (unsigned) as f register contents, i.e. NaN-boxed
  [[nodiscard]] auto to_freg(gcc_jit_rvalue *value, size_t n_bytes) const
      -> gcc_jit_rvalue *;
  // The slow path of an FP load or store at pc: call slow_path, then join
  auto call_fp_access(MemoryAccess const &access, reg_t pc, FpAccess slow_path,
                      uint32_t freg, bool is_load) -> void;

  // Parts of translate_op()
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
};
#endif
} // namespace gccjit