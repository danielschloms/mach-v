/**
 * @file
 * @author Daniel Schloms
 * @brief Block functions: creation, entry switch, finalization (control flow
 * between the recorded instructions) and the exported wrapper.
 */

#include <algorithm>
#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <cstdint>
#include <cstdlib>
#include <isa/traits.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <ranges>
#include <span>
#include <utility/message.hpp>
#include <vector>

namespace gccjit {

// calloc() instead of new: fresh pages of the host are not cleared again
// NOLINTBEGIN(cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory)
auto EntryTableDeleter::operator()(EntryTable *const table) const -> void {
  std::free(table);
}

auto make_entry_table() -> EntryTablePtr {
  auto *const table =
      static_cast<EntryTable *>(std::calloc(1, sizeof(EntryTable)));
  if (table == nullptr) {
    message::fatal("[JIT] Error, no memory for the entry table");
  }
  return EntryTablePtr{table};
}
// NOLINTEND(cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory)

GCCJIT::GCCJIT(size_t const index, JITParent const *parent, CPU *cpu,
               gcc_jit_context *batch_context)
    : cpu_(cpu), parent(parent),
      name(std::string("bf_") + std::to_string(index)),
      internal_name(std::string("bfi_") + std::to_string(index)), index(index),
      context(batch_context) {
  block_vector.reserve(block_vector_reserve);
}

auto GCCJIT::init() -> void {
  pc_param =
      gcc_jit_context_new_param(context, nullptr, parent->types.reg_type, "PC");
  // Internal: only blocks that get a wrapper (make_wrapper()) are compiled
  function = gcc_jit_context_new_function(
      context, nullptr, GCC_JIT_FUNCTION_INTERNAL, parent->types.void_type,
      internal_name.c_str(), 1, &pc_param, 0);
  jump_block = gcc_jit_function_new_block(function, "jump_block");
  icount = gcc_jit_function_new_temp(function, nullptr, parent->types.u64_type);
  state_cache.init(context, function, parent->types.u64_type,
                   parent->types.u64_ptr_type);
}

auto GCCJIT::rebind(gcc_jit_context *const batch_context) -> void {
  if (initialized) {
    message::fatal("[JIT] Error, rebind() of a JIT that has recorded");
  }
  context = batch_context;
}

auto GCCJIT::make_wrapper() const -> void {
  auto *param =
      gcc_jit_context_new_param(context, nullptr, parent->types.reg_type, "PC");
  auto *const wrapper = gcc_jit_context_new_function(
      context, nullptr, GCC_JIT_FUNCTION_EXPORTED, parent->types.void_type,
      name.c_str(), 1, &param, 0);
  auto *const block = gcc_jit_function_new_block(wrapper, "entry");
  auto *arg = gcc_jit_param_as_rvalue(param);
  auto *const call =
      gcc_jit_context_new_call(context, nullptr, function, 1, &arg);
  gcc_jit_rvalue_set_bool_require_tail_call(call, 1);
  gcc_jit_block_add_eval(block, nullptr, call);
  gcc_jit_block_end_with_void_return(block, nullptr);
}

auto GCCJIT::get_jump_target(reg_t const pc) -> gcc_jit_block * {
  auto const it = std::ranges::find(block_vector, pc, &BlockInfo::target_pc);
  return it != block_vector.end() ? it->block : get_exit_block(pc);
}

auto GCCJIT::end_branch(BlockInfo const &block_info) -> void {
  // cpu.pc is only stored on the exits
  gcc_jit_block_end_with_conditional(
      exit_block_of(block_info), nullptr, block_info.taken,
      get_jump_target(block_info.taken_target),
      get_jump_target(block_info.not_taken_target));
}

auto GCCJIT::entry_pc() const -> gcc_jit_rvalue * {
  auto *pc = gcc_jit_param_as_rvalue(pc_param);
  static_assert(isa::insn_alignment % 2 == 0);
  // No entry has an odd address. Not a branch: with one before the switch, GCC
  // allocates the registers worse (3 % slower floating-point loops).
  auto const make_odd_if = [&](gcc_jit_rvalue *const condition) -> void {
    pc = gcc_jit_context_new_binary_op(
        context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR, parent->types.reg_type,
        pc, to_reg_t(condition));
  };
  if (required_states_ != 0) {
    auto *const states = imm_rval(required_states_, false);
    make_odd_if(gcc_jit_context_new_comparison(
        context, nullptr, GCC_JIT_COMPARISON_NE,
        gcc_jit_context_new_binary_op(
            context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND,
            parent->types.reg_type, csr_rval(mstatus), states),
        states));
  }
  if (!requires_legal_frm_) {
    return pc;
  }
  constexpr reg_t frm_bits = 0xe0U; // Bits 5-7 of fcsr
  constexpr reg_t highest_legal = static_cast<reg_t>(rm_rmm) << 5U;
  auto *const mode = gcc_jit_context_new_binary_op(
      context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, parent->types.reg_type,
      csr_rval(fcsr), imm_rval(frm_bits, false));
  make_odd_if(gcc_jit_context_new_comparison(context, nullptr,
                                             GCC_JIT_COMPARISON_GT, mode,
                                             imm_rval(highest_legal, false)));
  return pc;
}

auto GCCJIT::finalize(BatchTargets const &targets,
                      std::span<reg_t const> const entries) -> void {
  batch_targets_ = &targets;
  if (block_vector.empty()) {
    message::fatal("[JIT] Error, finalize() called with empty block_vector");
  }

  gcc_jit_block_add_assignment(
      jump_block, nullptr, icount,
      gcc_jit_context_new_rvalue_from_long(context, parent->types.u64_type, 0));
  // Load the cached state on entry
  state_cache.load_all(jump_block);

  // Only the entries are cases, so GCC sees the trace as straight-line code
  // between them. Any other PC returns without executing anything (the caller
  // sees that the instruction count did not change).
  auto cases = std::vector<gcc_jit_case *>{};
  for (auto const pc : entries) {
    auto const it = std::ranges::find(block_vector, pc, &BlockInfo::target_pc);
    if (it == block_vector.end()) {
      continue;
    }
    auto *const pc_rval = imm_rval(pc, false);
    cases.push_back(
        gcc_jit_context_new_case(context, pc_rval, pc_rval, it->block));
  }
  auto *const no_entry = gcc_jit_function_new_block(function, "no_entry");
  gcc_jit_block_end_with_void_return(no_entry, nullptr);
  gcc_jit_block_end_with_switch(jump_block, nullptr, entry_pc(), no_entry,
                                static_cast<int>(cases.size()), cases.data());

  // Control flow between the instructions, for the state cache
  auto const n_instructions = block_vector.size();
  auto successors = std::vector<std::vector<size_t>>(n_instructions);
  auto const add_successor = [&](size_t const from, reg_t const pc) -> void {
    auto const it = std::ranges::find(block_vector, pc, &BlockInfo::target_pc);
    if (it != block_vector.end()) {
      successors.at(from).push_back(
          static_cast<size_t>(it - block_vector.begin()));
    }
  };
  for (size_t i = 0; i < n_instructions; ++i) {
    auto const &info = block_vector.at(i);
    if (info.branch_block) {
      add_successor(i, info.taken_target);
      add_successor(i, info.not_taken_target);
    } else if (i + 1 < n_instructions) {
      successors.at(i).push_back(i + 1);
    } else if (last_rel && !leaves_) {
      add_successor(i, last_rel_next_pc);
    }
  }

  // All but the last instruction: continue with the next one. Exits belong to
  // the instruction they leave from.
  for (size_t i = 0; i + 1 < n_instructions; ++i) {
    auto const &info = block_vector.at(i);
    state_cache.begin_instruction(i);
    if (info.branch_block) {
      end_branch(info);
    } else {
      gcc_jit_block_end_with_jump(exit_block_of(info), nullptr,
                                  block_vector.at(i + 1).block);
    }
  }

  auto const &last = block_vector.back();
  auto *const last_exit = exit_block_of(last);
  state_cache.begin_instruction(n_instructions - 1);
  if (last.branch_block) {
    end_branch(last);
  } else if (last_rel) {
    // Regular increment or jal: continue at the next PC
    gcc_jit_block_end_with_jump(last_exit, nullptr,
                                leaves_ ? get_exit_block(last_rel_next_pc)
                                        : get_jump_target(last_rel_next_pc));
  } else if (last.indirect_target != nullptr) {
    // jalr: the translation stored cpu.pc. Chain to the target if it is
    // compiled.
    gcc_jit_block_end_with_jump(
        last_exit, nullptr,
        state_cache.store_block(get_table_exit(last.indirect_target)));
  } else {
    // ecall, mret: the translation stored cpu.pc. Always return to the run
    // loop. The return block adds the instruction count.
    gcc_jit_block_end_with_jump(last_exit, nullptr,
                                state_cache.store_block(get_return_block()));
  }

  // All instructions are translated: the set of cached values is complete
  state_cache.finalize(successors);
}

} // namespace gccjit