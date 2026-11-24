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

namespace gccjit {

static constexpr auto block_vector_reserve = 20;
#ifdef INTERPRETED
class GCCJIT {
public:
  GCCJIT([[maybe_unused]] size_t const index,
         [[maybe_unused]] JITParent const *parent) {}
};
#else
class GCCJIT {
private:
  gcc_jit_block *return_block = nullptr;

  auto tb_end_block(gcc_jit_block *block) -> void;

  auto get_return_block() -> gcc_jit_block *;

  /**
   * @brief Handle self chaining of branch blocks
   * @returns true if there is a self chain, either taken or not taken, false if
   * not
   */
  auto handle_branch_chaining(BlockInfo const &block_info) -> bool;

public:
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
  // gcc_jit_context_new_rvalue_from_long(context, parent->types.u64_type, 0);
  std::array<gcc_jit_lvalue *, 32> guest_regs{nullptr};
  std::array<bool, 32> dirty{false};
  std::array<bool, 32> initial_required{false};

  GCCJIT() = delete;
  GCCJIT(GCCJIT const &) = delete;
  auto operator=(GCCJIT const &) -> GCCJIT & = delete;
  GCCJIT(GCCJIT &&) = default;
  auto operator=(GCCJIT &&) -> GCCJIT & = default;
  ~GCCJIT() = default;

  GCCJIT(size_t index, JITParent const *parent);

  auto compile() -> InstructionBlock;

  [[nodiscard]] constexpr auto reg_rval(unsigned const reg) const
      -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(parent->reg_lvals[reg]);
  }

  [[nodiscard]] constexpr auto greg_rval(unsigned const reg) const
      -> gcc_jit_rvalue * {
    return gcc_jit_lvalue_as_rvalue(guest_regs[reg]);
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

  // [[nodiscard]] constexpr auto cond_signed_reg_rval(unsigned const reg,
  //                                                   bool const is_signed) const
  //     -> gcc_jit_rvalue * {
  //   auto *rval = gcc_jit_lvalue_as_rvalue(parent->reg_lvals[reg]);
  //   return is_signed ? to_signed_reg_t_bitcast(rval) : rval;
  // }

  [[nodiscard]] constexpr auto cond_signed_greg_rval(unsigned const reg,
                                                     bool const is_signed) const
      -> gcc_jit_rvalue * {
    auto *rval = gcc_jit_lvalue_as_rvalue(guest_regs[reg]);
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

  auto translate_nop(CPU &cpu, reg_t pc_increment) -> void;

  auto translate_binary(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                        gcc_jit_binary_op op, bool arith_shift,
                        reg_t pc_increment) -> void;

  auto translate_binary_imm(CPU &cpu, uint32_t rs1, uint32_t imm, uint32_t rd,
                            gcc_jit_binary_op op, bool arith_shift,
                            reg_t pc_increment) -> void;

  auto translate_binary_cmp(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                            gcc_jit_comparison cmp_op, bool is_signed,
                            reg_t pc_increment) -> void;

  auto translate_binary_imm_cmp(CPU &cpu, uint32_t rs1, uint32_t imm,
                                uint32_t rd, gcc_jit_comparison cmp_op,
                                bool is_signed, reg_t pc_increment) -> void;

  auto translate_assign(CPU &cpu, uint32_t rd, uint32_t value,
                        reg_t pc_increment) -> void;

  auto translate_load(CPU &cpu, uint32_t rd, uint32_t rs1, uint32_t offset,
                      size_t n_bytes, reg_t pc_increment, bool is_signed)
      -> void;

  auto translate_store(CPU &cpu, uint32_t rs2, uint32_t rs1, uint32_t offset,
                       size_t n_bytes, reg_t pc_increment) -> void;

  auto translate_branch(CPU &cpu, uint32_t rs1, uint32_t rs2,
                        reg_t taken_offset, reg_t not_taken_offset,
                        gcc_jit_comparison cmp_op, bool signed_op,
                        bool initial_taken) -> void;

  auto translate_jal(CPU &cpu, uint32_t rd, reg_t simm, reg_t pc_increment)
      -> void;

  auto translate_jalr(CPU &cpu, uint32_t rd, uint32_t rs1, reg_t simm,
                      reg_t pc_increment) -> void;

  auto translate_div(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                     gcc_jit_binary_op op, bool is_signed) -> void;

  auto translate_mulh(CPU &cpu, uint32_t rs1, uint32_t rs2, uint32_t rd,
                      bool signed_rs1, bool signed_rs2) -> void;

  auto translate_ecall(CPU &cpu, uint32_t xtvec_csr, uint32_t xcause_csr,
                       reg_t code) -> void;

  auto translate_csr_jump(CPU &cpu, uint32_t csr) -> void;

  // Zicsr

  auto translate_csrrw(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd) -> void;

  auto translate_csrrs(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd) -> void;

  auto translate_csrrc(CPU &cpu, uint32_t rs1, reg_t csr, uint32_t rd) -> void;

  auto translate_csrrwi(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void;

  auto translate_csrrsi(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void;

  auto translate_csrrci(CPU &cpu, reg_t imm, reg_t csr, uint32_t rd) -> void;

  // Helpers

  auto prelude(char const *name) -> gcc_jit_block *;

  auto postlude_rel(CPU &cpu, gcc_jit_block *block, reg_t const pc_increment)
      -> void;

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
};
#endif
} // namespace gccjit