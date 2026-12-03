#include <algorithm>
#include <architecture/riscv.hpp>
#include <cstdint>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <print>

namespace gccjit {

GCCJIT::GCCJIT(size_t const index, JITParent const *parent, CPU *cpu,
               std::vector<InstructionBlock> *tb_vector,
               gcc_jit_context *batch_context)
    : cpu_(cpu), tb_vector_(tb_vector), parent(parent),
      name(std::string("bf_") + std::to_string(index)),
      internal_name(std::string("bfi_") + std::to_string(index)), index(index),
      context(batch_context) {
  block_vector.reserve(block_vector_reserve);
  case_vector.reserve(block_vector_reserve);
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
    std::println("[JIT] Error, rebind() of a JIT that has recorded");
    std::exit(EXIT_FAILURE);
  }
  context = batch_context;
}

auto GCCJIT::make_wrapper() -> void {
  auto *param =
      gcc_jit_context_new_param(context, nullptr, parent->types.reg_type, "PC");
  auto *const wrapper = gcc_jit_context_new_function(
      context, nullptr, GCC_JIT_FUNCTION_EXPORTED, parent->types.void_type,
      name.c_str(), 1, &param, 0);
  auto *const block = gcc_jit_function_new_block(wrapper, "entry");
  auto arg = gcc_jit_param_as_rvalue(param);
  auto *const call =
      gcc_jit_context_new_call(context, nullptr, function, 1, &arg);
  gcc_jit_rvalue_set_bool_require_tail_call(call, 1);
  gcc_jit_block_add_eval(block, nullptr, call);
  gcc_jit_block_end_with_void_return(block, nullptr);
}

auto GCCJIT::handle_branch_chaining(BlockInfo const &block_info) -> bool {
  auto const taken_target_pc = block_info.taken_target;
  auto const not_taken_target_pc = block_info.not_taken_target;

  auto *jit_branch_taken_rval =
      gcc_jit_context_new_comparison(context, nullptr, GCC_JIT_COMPARISON_EQ,
                                     gcc_jit_lvalue_as_rvalue(parent->pc_lval),
                                     imm_rval(taken_target_pc, false));

  auto found_taken_target = false;
  auto found_not_taken_target = false;
  auto taken_target_index = 0;
  auto not_taken_target_index = 0;
  for (size_t i = 0; i < block_vector.size(); ++i) {
    // TODO: can this be more efficient?
    if (block_vector[i].target_pc == taken_target_pc) {
      // Branch target found within block
      found_taken_target = true;
      taken_target_index = i;
    }
    if (block_vector[i].target_pc == not_taken_target_pc) {
      // Branch target found within block
      found_not_taken_target = true;
      not_taken_target_index = i;
    }
  }
  if (found_taken_target || found_not_taken_target) {
    // If a self chain on either taken, not taken, or both was found, end on
    // conditional and jump to appropriate blocks
    gcc_jit_block_end_with_conditional(
        exit_block_of(block_info), nullptr, jit_branch_taken_rval,
        found_taken_target ? block_vector[taken_target_index].block
                           : get_check_f_return_block(taken_target_pc),
        found_not_taken_target ? block_vector[not_taken_target_index].block
                               : get_check_f_return_block(not_taken_target_pc));
    return true;
  }
  return false;
}

auto GCCJIT::finalize(BatchTargets const &targets) -> void {
  batch_targets_ = &targets;
  if (block_vector.empty()) {
    std::println("[JIT] Error, finalize() called with empty block_vector");
    std::exit(EXIT_FAILURE);
  }

  gcc_jit_block_add_assignment(
      jump_block, nullptr, icount,
      gcc_jit_context_new_rvalue_from_long(context, parent->types.u64_type, 0));
  // Load the cached state on entry
  state_cache.load_all(jump_block);

  // Jump block ends witch switch
  gcc_jit_block_end_with_switch(
      jump_block, nullptr, gcc_jit_param_as_rvalue(pc_param),
      block_vector[0].block, case_vector.size(), case_vector.data());

  for (size_t i_blk = 0; i_blk + 1 < block_vector.size(); ++i_blk) {
    if (!block_vector[i_blk].branch_block) {
      // Non-branch blocks (except the last one) target the next block
      gcc_jit_block_end_with_jump(exit_block_of(block_vector[i_blk]), nullptr,
                                  block_vector[i_blk + 1].block);
    } else {
      // Branch blocks target the next block and a return block. Whether we
      // return on taken or not taken depends on the first time the branch was
      // hit, as only the initial path is in the DBT block

      // Do this for now (slightly inefficient)
      // Result can be discarded, a branch that's not at the end guarantees
      // that either the taken or not taken path is in the same block
      (void)handle_branch_chaining(block_vector[i_blk]);
    }
  }

  auto const last_block_info = block_vector.back();
  auto *const last_exit = exit_block_of(last_block_info);
  auto const end_branch = last_block_info.branch_block;
  if (end_branch) {
    auto const self_chain = handle_branch_chaining(block_vector.back());
    if (!self_chain) {
      // Self chaining happens in handle_branch_chaining()
      // No chain -> handle here. The return block adds the instruction count
      gcc_jit_block_end_with_jump(last_exit, nullptr, get_return_block());
    }
  } else {
    // Last block is relative jump (either regular increment or JAL)
    if (last_rel) {
      // For relative jumps PC only has to be written if we exit, check for self
      // jumps
      auto const it =
          std::ranges::find_if(block_vector.begin(), block_vector.end(),
                               [this](const BlockInfo &block) -> auto {
                                 return block.target_pc == last_rel_next_pc;
                               });

      if (it != block_vector.end()) {
        // Self chain: no need to update PC or icount yet
        gcc_jit_block_end_with_jump(last_exit, nullptr, it->block);
      } else {
        // Actual exit. The exit block adds the instruction count
        gcc_jit_block_add_assignment(
            last_exit, nullptr, parent->pc_lval,
            gcc_jit_context_new_rvalue_from_long(
                context, parent->types.reg_type, last_rel_next_pc));
        gcc_jit_block_end_with_jump(last_exit, nullptr,
                                    get_check_f_return_block(last_rel_next_pc));
      }
    } else {
      // Otherwise return. The return block adds the instruction count
      gcc_jit_block_end_with_jump(last_exit, nullptr, get_return_block());
    }
  }

  // All instructions are translated: the set of cached values is complete
  state_cache.finalize();
}

} // namespace gccjit