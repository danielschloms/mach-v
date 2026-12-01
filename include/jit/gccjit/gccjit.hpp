/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides relevant structs for JIT compilation and
 * execution of translated instructions.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <array>
#include <chrono>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <jit/gccjit/names.hpp>
#include <jit/gccjit/parent.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <print>
#include <string>
#include <vector>
#ifdef MACHV_PERF
#include <unordered_map>
#endif

#if defined(MACHV_PERF) && !defined(INTERPRETED)
namespace perf {
class Emitter;
}
#endif

namespace gccjit {

#if defined(MACHV_PERF) && !defined(INTERPRETED)
// Emits the scheduling function of an instruction (generated performance
// model, see include/perf/perf.hpp)
using PerfEmitFn = void (*)(perf::Emitter &, CPU &, Instruction, reg_t);
#endif

static constexpr auto block_vector_reserve = 20;
#ifdef INTERPRETED
class GCCJIT {
public:
  GCCJIT([[maybe_unused]] size_t const index,
         [[maybe_unused]] JITParent const *parent, [[maybe_unused]] void *a,
         [[maybe_unused]] void *b) {}
};
#else
class GCCJIT {
private:
  gcc_jit_block *return_block_ = nullptr;
  CPU *cpu_;
  std::vector<InstructionBlock> *tb_vector_;

  auto tb_end_block(gcc_jit_block *block) -> void;

  auto get_return_block() -> gcc_jit_block *;

  auto get_check_f_return_block(reg_t pc) -> gcc_jit_block *;

  /**
   * @brief Handle self chaining of branch blocks
   * @returns true if there is a self chain, either taken or not taken, false if
   * not
   */
  auto handle_branch_chaining(BlockInfo const &block_info) -> bool;

public:
  /// Tag type to construct a JIT that records no translations.
  struct DisabledTag {};

  // If false, all translate_* functions are no-ops. Used to interpret known
  // (but not yet compiled) blocks without recording them again.
  bool enabled = true;
  bool initialized = false;
  bool done = false;
  bool has_branches = false;
  bool last_rel = false;
  reg_t last_rel_next_pc = 0;

  JITParent const *parent;
  std::string name;
  size_t index;

  std::vector<BlockInfo> block_vector;
  std::vector<gcc_jit_case *> case_vector;

  gcc_jit_param *pc_param = nullptr;
  gcc_jit_context *context = nullptr;
  gcc_jit_function *function = nullptr;
  gcc_jit_block *jump_block = nullptr;
  gcc_jit_lvalue *icount = nullptr;

#ifdef MACHV_PERF
  // Scheduling function of the instruction being translated, emitted into its
  // block by prelude()
  PerfEmitFn perf_emit = nullptr;
  Instruction perf_insn = 0;
  reg_t perf_pc = 0;
  // Functions imported into this context, by name
  std::unordered_map<std::string, gcc_jit_function *> perf_imports;
  size_t perf_n_locals = 0;

  auto perf_arm(PerfEmitFn const emit, Instruction const insn, reg_t const pc)
      -> void {
    perf_emit = emit;
    perf_insn = insn;
    perf_pc = pc;
  }
#endif

  GCCJIT() = delete;
  GCCJIT(GCCJIT const &) = delete;
  auto operator=(GCCJIT const &) -> GCCJIT & = delete;
  GCCJIT(GCCJIT &&) = default;
  auto operator=(GCCJIT &&) -> GCCJIT & = default;
  ~GCCJIT() = default;

  GCCJIT(size_t index, JITParent const *parent, CPU *cpu,
         std::vector<InstructionBlock> *tb_vector);

  explicit GCCJIT([[maybe_unused]] DisabledTag tag)
      : cpu_(nullptr), tb_vector_(nullptr), enabled(false), parent(nullptr),
        index(0) {}

  /**
   * @brief Finalize and compile the block (finalize() + compile_finalized()).
   */
  auto compile() -> InstructionBlock;

  /**
   * @brief Terminate all blocks of the function, including chaining to other
   * (compiled) translation blocks. Reads the PC target map and the translation
   * block vector, so it has to run on the execution thread.
   */
  auto finalize() -> void;

  /**
   * @brief Compile a finalized function. Only touches this JIT's own context,
   * so it may run on a different thread than the execution thread.
   */
  auto compile_finalized() -> InstructionBlock;

  [[nodiscard]] constexpr auto reg_lval(unsigned const reg) const
      -> gcc_jit_lvalue * {
    return parent->reg_lvals[reg];
  }

  [[nodiscard]] constexpr auto reg_rval(unsigned const reg) const
      -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(parent->reg_lvals[reg]);
  }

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

  [[nodiscard]] constexpr auto cond_signed_reg_rval(unsigned const reg,
                                                    bool const is_signed) const
      -> gcc_jit_rvalue * {
    auto *rval = gcc_jit_lvalue_as_rvalue(parent->reg_lvals[reg]);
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

  [[nodiscard]] constexpr auto cond_signed_reg_t(bool const is_signed) const
      -> gcc_jit_type * {
    return is_signed ? parent->types.signed_reg_type : parent->types.reg_type;
  }

  [[nodiscard]] constexpr auto imm_rval(reg_t const imm,
                                        bool const is_signed) const
      -> gcc_jit_rvalue * {
    // TODO: not all rvals are reg_t, could do with more specialization
    auto *rval = gcc_jit_context_new_rvalue_from_long(
        context, parent->types.reg_type, imm);
    return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  }

  // --- Instruction translation ---

  auto translate_nop(CPU &cpu, reg_t pc_increment) -> void {
    if (enabled) {
      translate_nop_impl(cpu, pc_increment);
    }
  }

  auto translate_binary(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                        gcc_jit_binary_op op, bool arith_shift,
                        reg_t pc_increment) -> void {
    if (enabled) {
      translate_binary_impl(cpu, rs1, rs2, rd, op, arith_shift, pc_increment);
    }
  }

  auto translate_binary_imm(CPU &cpu, uint32_t rs1, uint32_t imm, uint32_t rd,
                            gcc_jit_binary_op op, bool arith_shift,
                            reg_t pc_increment) -> void {
    if (enabled) {
      translate_binary_imm_impl(cpu, rs1, imm, rd, op, arith_shift,
                                pc_increment);
    }
  }

  auto translate_binary_cmp(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                            gcc_jit_comparison cmp_op, bool is_signed,
                            reg_t pc_increment) -> void {
    if (enabled) {
      translate_binary_cmp_impl(cpu, rs1, rs2, rd, cmp_op, is_signed,
                                pc_increment);
    }
  }

  auto translate_binary_imm_cmp(CPU &cpu, uint32_t rs1, uint32_t imm,
                                uint32_t rd, gcc_jit_comparison cmp_op,
                                bool is_signed, reg_t pc_increment) -> void {
    if (enabled) {
      translate_binary_imm_cmp_impl(cpu, rs1, imm, rd, cmp_op, is_signed,
                                    pc_increment);
    }
  }

  auto translate_assign(CPU &cpu, uint32_t rd, uint32_t value,
                        reg_t pc_increment) -> void {
    if (enabled) {
      translate_assign_impl(cpu, rd, value, pc_increment);
    }
  }

  auto translate_load(CPU &cpu, uint32_t rd, uint32_t rs1, uint32_t offset,
                      size_t n_bytes, reg_t pc_increment, bool is_signed)
      -> void {
    if (enabled) {
      translate_load_impl(cpu, rd, rs1, offset, n_bytes, pc_increment,
                          is_signed);
    }
  }

  auto translate_store(CPU &cpu, uint32_t rs2, uint32_t rs1, uint32_t offset,
                       size_t n_bytes, reg_t pc_increment) -> void {
    if (enabled) {
      translate_store_impl(cpu, rs2, rs1, offset, n_bytes, pc_increment);
    }
  }

  auto translate_branch(CPU &cpu, uint32_t rs1, uint32_t rs2,
                        reg_t taken_offset, reg_t not_taken_offset,
                        gcc_jit_comparison cmp_op, bool signed_op,
                        bool initial_taken) -> void {
    if (enabled) {
      translate_branch_impl(cpu, rs1, rs2, taken_offset, not_taken_offset,
                            cmp_op, signed_op, initial_taken);
    }
  }

  auto translate_jal(CPU &cpu, uint32_t rd, reg_t simm, reg_t pc_increment)
      -> void {
    if (enabled) {
      translate_jal_impl(cpu, rd, simm, pc_increment);
    }
  }

  auto translate_jalr(CPU &cpu, uint32_t rd, uint32_t rs1, reg_t simm,
                      reg_t pc_increment) -> void {
    if (enabled) {
      translate_jalr_impl(cpu, rd, rs1, simm, pc_increment);
    }
  }

  auto translate_div(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                     gcc_jit_binary_op op, bool is_signed) -> void {
    if (enabled) {
      translate_div_impl(cpu, rs1, rs2, rd, op, is_signed);
    }
  }

  auto translate_mulh(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                      bool signed_rs1, bool signed_rs2) -> void {
    if (enabled) {
      translate_mulh_impl(cpu, rs1, rs2, rd, signed_rs1, signed_rs2);
    }
  }

  auto translate_ecall(CPU &cpu, uint32_t xtvec_csr, uint32_t xcause_csr,
                       reg_t code) -> void {
    if (enabled) {
      translate_ecall_impl(cpu, xtvec_csr, xcause_csr, code);
    }
  }

  auto translate_csr_jump(CPU &cpu, uint32_t csr) -> void {
    if (enabled) {
      translate_csr_jump_impl(cpu, csr);
    }
  }

  // Zicsr

  auto translate_csrrw(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd) -> void {
    if (enabled) {
      translate_csrrw_impl(cpu, rs1, csr, rd);
    }
  }

  auto translate_csrrs(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd) -> void {
    if (enabled) {
      translate_csrrs_impl(cpu, rs1, csr, rd);
    }
  }

  auto translate_csrrc(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd) -> void {
    if (enabled) {
      translate_csrrc_impl(cpu, rs1, csr, rd);
    }
  }

  auto translate_csrrwi(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void {
    if (enabled) {
      translate_csrrwi_impl(cpu, imm, csr, rd);
    }
  }

  auto translate_csrrsi(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void {
    if (enabled) {
      translate_csrrsi_impl(cpu, imm, csr, rd);
    }
  }

  auto translate_csrrci(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void {
    if (enabled) {
      translate_csrrci_impl(cpu, imm, csr, rd);
    }
  }

  // Helpers

  auto prelude(char const *name) -> gcc_jit_block *;

  auto postlude_rel(CPU &cpu, gcc_jit_block *block, reg_t const pc_increment,
                    gcc_jit_block *exit_block = nullptr) -> void;

  [[nodiscard]] auto mem_type(size_t n_bytes, bool is_signed) const
      -> gcc_jit_type *;

  [[nodiscard]] auto mem_ptr_type(size_t n_bytes, bool is_signed) const
      -> gcc_jit_type *;

  [[nodiscard]] auto direct_mem_lval(gcc_jit_rvalue *address, size_t n_bytes,
                                     bool is_signed) const -> gcc_jit_lvalue *;

  auto postlude_abs(CPU &cpu, gcc_jit_block *block) -> void;

  auto postlude_branch(CPU &cpu, gcc_jit_block *block, bool initial_taken,
                       reg_t pc_taken, reg_t pc_not_taken) -> void;

  // Register + value printing

  auto print_write(gcc_jit_block *block, unsigned const rd) -> void;

  auto print_read_two(gcc_jit_block *block, unsigned const rs1,
                      unsigned const rs2) -> void;

  auto print_read_one(gcc_jit_block *block, unsigned const reg) -> void;

  auto print_read_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                      gcc_jit_rvalue *mem_addr) -> void;

  auto print_write_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                       gcc_jit_rvalue *mem_addr) -> void;

  auto print_dash(gcc_jit_block *block) -> void;

private:
  // Actual translations, only called if the JIT is enabled
  auto translate_nop_impl(CPU &cpu, reg_t pc_increment) -> void;
  auto translate_binary_impl(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                             gcc_jit_binary_op op, bool arith_shift,
                             reg_t pc_increment) -> void;
  auto translate_binary_imm_impl(CPU &cpu, uint32_t rs1, uint32_t imm,
                                 uint32_t rd, gcc_jit_binary_op op,
                                 bool arith_shift, reg_t pc_increment) -> void;
  auto translate_binary_cmp_impl(CPU &cpu, uint32_t rs1, uint32_t rs2,
                                 uint32_t rd, gcc_jit_comparison cmp_op,
                                 bool is_signed, reg_t pc_increment) -> void;
  auto translate_binary_imm_cmp_impl(CPU &cpu, uint32_t rs1, uint32_t imm,
                                     uint32_t rd, gcc_jit_comparison cmp_op,
                                     bool is_signed, reg_t pc_increment)
      -> void;
  auto translate_assign_impl(CPU &cpu, uint32_t rd, uint32_t value,
                             reg_t pc_increment) -> void;
  auto translate_load_impl(CPU &cpu, uint32_t rd, uint32_t rs1, uint32_t offset,
                           size_t n_bytes, reg_t pc_increment, bool is_signed)
      -> void;
  auto translate_store_impl(CPU &cpu, uint32_t rs2, uint32_t rs1,
                            uint32_t offset, size_t n_bytes, reg_t pc_increment)
      -> void;
  auto translate_branch_impl(CPU &cpu, uint32_t rs1, uint32_t rs2,
                             reg_t taken_offset, reg_t not_taken_offset,
                             gcc_jit_comparison cmp_op, bool signed_op,
                             bool initial_taken) -> void;
  auto translate_jal_impl(CPU &cpu, uint32_t rd, reg_t simm, reg_t pc_increment)
      -> void;
  auto translate_jalr_impl(CPU &cpu, uint32_t rd, uint32_t rs1, reg_t simm,
                           reg_t pc_increment) -> void;
  auto translate_div_impl(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                          gcc_jit_binary_op op, bool is_signed) -> void;
  auto translate_mulh_impl(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                           bool signed_rs1, bool signed_rs2) -> void;
  auto translate_ecall_impl(CPU &cpu, uint32_t xtvec_csr, uint32_t xcause_csr,
                            reg_t code) -> void;
  auto translate_csr_jump_impl(CPU &cpu, uint32_t csr) -> void;
  auto translate_csrrw_impl(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd)
      -> void;
  auto translate_csrrs_impl(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd)
      -> void;
  auto translate_csrrc_impl(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd)
      -> void;
  auto translate_csrrwi_impl(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd)
      -> void;
  auto translate_csrrsi_impl(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd)
      -> void;
  auto translate_csrrci_impl(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd)
      -> void;
};
#endif
} // namespace gccjit