#include <algorithm>
#include <architecture/riscv.hpp>
#include <cstdint>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <print>
#include <ranges>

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
  builtin_expect =
      gcc_jit_context_get_builtin_function(context, "__builtin_expect");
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
      block_vector.front().block, case_vector.size(), case_vector.data());

  // All but the last instruction: continue with the next one
  for (auto const &[info, next] : std::views::pairwise(block_vector)) {
    if (info.branch_block) {
      end_branch(info);
    } else {
      gcc_jit_block_end_with_jump(exit_block_of(info), nullptr, next.block);
    }
  }

  auto const &last = block_vector.back();
  auto *const last_exit = exit_block_of(last);
  if (last.branch_block) {
    end_branch(last);
  } else if (last_rel) {
    // Regular increment or jal: continue at the next PC
    gcc_jit_block_end_with_jump(last_exit, nullptr,
                                get_jump_target(last_rel_next_pc));
  } else {
    // jalr, ecall, mret: the translation stored cpu.pc. The return block adds
    // the instruction count.
    gcc_jit_block_end_with_jump(last_exit, nullptr, get_return_block());
  }

  // All instructions are translated: the set of cached values is complete
  state_cache.finalize();
}

} // namespace gccjit