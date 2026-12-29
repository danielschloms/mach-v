/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides common JIT compilation functionality
 * required for all instructions.
 */

#include <architecture/riscv.hpp>
#include <array>
#include <bit>
#include <cpu/cpu.hpp>
#include <isa/traits.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>

namespace gccjit {

// --- Private function definitions ---

auto GCCJIT::tb_end_block(gcc_jit_block *block) const -> void {
  gcc_jit_block_add_assignment_op(block, nullptr, parent->icount_lval,
                                  GCC_JIT_BINARY_OP_PLUS,
                                  gcc_jit_lvalue_as_rvalue(icount));
}

auto GCCJIT::get_return_block() -> gcc_jit_block * {
  if (return_block_ == nullptr) {
    return_block_ = gcc_jit_function_new_block(function, "return");
    tb_end_block(return_block_);
    gcc_jit_block_end_with_void_return(return_block_, nullptr);
  }
  return return_block_;
}

auto GCCJIT::make_call_block(gcc_jit_rvalue *const call) -> gcc_jit_block * {
  auto *call_block = gcc_jit_function_new_block(function, "call");
  // The target counts its own instructions, from zero
  tb_end_block(call_block);
  // Tail call to not grow the stack
  gcc_jit_rvalue_set_bool_require_tail_call(call, 1);
  gcc_jit_block_add_eval(call_block, nullptr, call);
  gcc_jit_block_end_with_void_return(call_block, nullptr);
  return call_block;
}

// All exit blocks (return, and calls of a compiled target or of a target in
// the same batch) add the instruction count of this block function exactly
// once, so callers must not add it themselves (tb_end_block()). Each exit
// writes the cached state back first (the target, or the run loop, reads it
// from memory): only what may have changed before it.
auto GCCJIT::get_exit_block(reg_t const pc) -> gcc_jit_block * {
  auto *const exit = gcc_jit_function_new_block(function, "exit");
  gcc_jit_block_add_assignment(exit, nullptr, parent->pc_lval,
                               imm_rval(pc, false));
  gcc_jit_block_end_with_jump(exit, nullptr,
                              state_cache.store_block(exit_target(pc)));
  return exit;
}

auto GCCJIT::get_leave_exit(reg_t const pc) -> gcc_jit_block * {
  if (leave_block_ == nullptr) {
    leave_pc_ = gcc_jit_function_new_local(function, nullptr,
                                           parent->types.reg_type, "leave_pc");
    leave_block_ = gcc_jit_function_new_block(function, "leave");
    gcc_jit_block_add_assignment(leave_block_, nullptr, parent->pc_lval,
                                 gcc_jit_lvalue_as_rvalue(leave_pc_));
    gcc_jit_block_end_with_jump(
        leave_block_, nullptr,
        state_cache.shared_store_block(get_return_block()));
  }
  auto *const exit = gcc_jit_function_new_block(function, "to_leave");
  gcc_jit_block_add_assignment(exit, nullptr, leave_pc_, imm_rval(pc, false));
  gcc_jit_block_end_with_jump(exit, nullptr, leave_block_);
  return exit;
}

auto GCCJIT::exit_target(reg_t const pc) -> gcc_jit_block * {
  // An entry of a block in the same batch, which is compiled with this block:
  // direct call
  if (batch_targets_ != nullptr) {
    if (auto const it = batch_targets_->find(pc); it != batch_targets_->end()) {
      auto *arg = imm_rval(pc, false);
      return make_call_block(
          gcc_jit_context_new_call(context, nullptr, it->second, 1, &arg));
    }
  }
  if (pc >= EntryTable::limit) {
    return get_return_block();
  }
  // An entry of a compiled block: call through its constant address
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access,cppcoreguidelines-pro-bounds-constant-array-index)
  if (auto const target =
          parent->entry_table->functions[pc / isa::insn_alignment];
      target != nullptr) {
    auto *const fun_ptr = gcc_jit_context_new_rvalue_from_ptr(
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        context, block_fn_type(), reinterpret_cast<void *>(target));
    auto *arg = imm_rval(pc, false);
    return make_call_block(gcc_jit_context_new_call_through_ptr(
        context, nullptr, fun_ptr, 1, &arg));
  }
  // Not an entry of a compiled block yet (maybe not even recorded): chain
  // through the table once it is
  return get_table_exit(imm_rval(pc, false));
}

auto GCCJIT::block_fn_type() -> gcc_jit_type * {
  if (block_fn_type_ == nullptr) {
    auto params = std::to_array({parent->types.reg_type});
    block_fn_type_ = gcc_jit_context_new_function_ptr_type(
        context, nullptr, parent->types.void_type, 1, params.data(), 0);
  }
  return block_fn_type_;
}

auto GCCJIT::get_table_exit(gcc_jit_rvalue *const pc) -> gcc_jit_block * {
  auto const &types = parent->types;
  if (chain_block_ == nullptr) {
    chain_pc_ = gcc_jit_function_new_local(function, nullptr, types.reg_type,
                                           "chain_pc");
    auto *const chain_pc = gcc_jit_lvalue_as_rvalue(chain_pc_);
    chain_block_ = gcc_jit_function_new_block(function, "chain");
    auto *const lookup = gcc_jit_function_new_block(function, "chain_lookup");

    // Targets outside the table return
    gcc_jit_block_end_with_conditional(
        chain_block_, nullptr,
        gcc_jit_context_new_comparison(context, nullptr, GCC_JIT_COMPARISON_LT,
                                       chain_pc,
                                       imm_rval(EntryTable::limit, false)),
        lookup, get_return_block());

    // target = entry_table.functions[chain_pc / isa::insn_alignment];
    // if (target) target(pc)
    auto *const target = gcc_jit_function_new_local(
        function, nullptr, block_fn_type(), "chain_target");
    auto *const table = gcc_jit_context_new_rvalue_from_ptr(
        context, gcc_jit_type_get_pointer(block_fn_type()),
        static_cast<void *>(parent->entry_table->functions.data()));
    auto *const entry_index = gcc_jit_context_new_binary_op(
        context, nullptr, GCC_JIT_BINARY_OP_RSHIFT, types.reg_type, chain_pc,
        imm_rval(std::countr_zero(isa::insn_alignment), false));
    gcc_jit_block_add_assignment(
        lookup, nullptr, target,
        gcc_jit_lvalue_as_rvalue(gcc_jit_context_new_array_access(
            context, nullptr, table, entry_index)));
    auto *const found = gcc_jit_context_new_comparison(
        context, nullptr, GCC_JIT_COMPARISON_NE,
        gcc_jit_lvalue_as_rvalue(target),
        gcc_jit_context_null(context, block_fn_type()));
    auto args = std::to_array({chain_pc});
    auto *const call = make_call_block(gcc_jit_context_new_call_through_ptr(
        context, nullptr, gcc_jit_lvalue_as_rvalue(target), 1, args.data()));
    gcc_jit_block_end_with_conditional(lookup, nullptr, found, call,
                                       get_return_block());
  }
  auto *const exit = gcc_jit_function_new_block(function, "to_chain");
  gcc_jit_block_add_assignment(exit, nullptr, chain_pc_, pc);
  gcc_jit_block_end_with_jump(exit, nullptr, chain_block_);
  return exit;
}

// --- Public function definitions ---

auto GCCJIT::publish_instruction_count(gcc_jit_block *const block) -> void {
  // Including this instruction, as in the interpreter. It is counted again at
  // its end, so the local count continues at -1.
  auto *const one = parent->const_1_rval;
  gcc_jit_block_add_assignment_op(block, nullptr, icount,
                                  GCC_JIT_BINARY_OP_PLUS, one);
  tb_end_block(block);
  gcc_jit_block_add_assignment(
      block, nullptr, icount,
      gcc_jit_context_new_unary_op(context, nullptr, GCC_JIT_UNARY_OP_MINUS,
                                   parent->types.u64_type, one));
}

auto GCCJIT::freg_lval(unsigned const reg) -> gcc_jit_lvalue * {
  return state_cache.local(cpu_->state.freg_ptr(reg), parent->types.double_type,
                           parent->types.double_ptr_type, true);
}

auto GCCJIT::freg_rval(unsigned const reg) -> gcc_jit_rvalue * {
  return gcc_jit_lvalue_as_rvalue(
      state_cache.local(cpu_->state.freg_ptr(reg), parent->types.double_type,
                        parent->types.double_ptr_type, false));
}

auto GCCJIT::add_call_with_registers(gcc_jit_block *const block,
                                     gcc_jit_rvalue *const call,
                                     GuestRegisters const used,
                                     gcc_jit_lvalue *const result) -> void {
  auto const for_each = [](uint32_t registers, auto const &action) -> void {
    for (; registers != 0; registers &= registers - 1) {
      action(static_cast<unsigned>(std::countr_zero(registers)));
    }
  };
  auto const memory = [&](gcc_jit_type *const ptr_type,
                          void *const address) -> gcc_jit_lvalue * {
    return gcc_jit_rvalue_dereference(
        gcc_jit_context_new_rvalue_from_ptr(context, ptr_type, address),
        nullptr);
  };
  auto const x_memory = [&](unsigned const reg) -> gcc_jit_lvalue * {
    return memory(parent->types.reg_ptr_type, cpu_->state.reg_ptr(reg));
  };
  auto const f_memory = [&](unsigned const reg) -> gcc_jit_lvalue * {
    return memory(parent->types.double_ptr_type, cpu_->state.freg_ptr(reg));
  };
  auto constexpr x0 = uint32_t{1} << zero;

  // The written ones are stored as well, in case the function leaves them
  // unchanged
  for_each((used.x_read | used.x_written) & ~x0,
           [&](unsigned const reg) -> void {
             gcc_jit_block_add_assignment(block, nullptr, x_memory(reg),
                                          reg_rval(reg));
           });
  for_each(used.f_read | used.f_written, [&](unsigned const reg) -> void {
    gcc_jit_block_add_assignment(block, nullptr, f_memory(reg), freg_rval(reg));
  });
  if (result != nullptr) {
    gcc_jit_block_add_assignment(block, nullptr, result, call);
  } else {
    gcc_jit_block_add_eval(block, nullptr, call);
  }
  for_each(used.x_written & ~x0, [&](unsigned const reg) -> void {
    gcc_jit_block_add_assignment(block, nullptr, reg_lval(reg),
                                 gcc_jit_lvalue_as_rvalue(x_memory(reg)));
  });
  for_each(used.f_written, [&](unsigned const reg) -> void {
    gcc_jit_block_add_assignment(block, nullptr, freg_lval(reg),
                                 gcc_jit_lvalue_as_rvalue(f_memory(reg)));
  });
}

auto GCCJIT::mem_type(size_t const n_bytes, bool const is_signed) const
    -> gcc_jit_type * {
  auto const &types = parent->types;
  switch (n_bytes) {
  case 1:
    return is_signed ? types.i8_type : types.u8_type;
  case 2:
    return is_signed ? types.i16_type : types.u16_type;
  case 4:
    return is_signed ? types.i32_type : types.u32_type;
  default:
    return is_signed ? types.i64_type : types.u64_type;
  }
}

auto GCCJIT::mem_ptr_type(size_t const n_bytes, bool const is_signed) const
    -> gcc_jit_type * {
  // Pointer types are created in the parent up front: getting the pointer type
  // of a parent type here would record a new object into the parent context
  auto const &types = parent->types;
  switch (n_bytes) {
  case 1:
    return is_signed ? types.i8_ptr_type : types.u8_ptr_type;
  case 2:
    return is_signed ? types.i16_ptr_type : types.u16_ptr_type;
  case 4:
    return is_signed ? types.i32_ptr_type : types.u32_ptr_type;
  default:
    return is_signed ? types.i64_ptr_type : types.u64_ptr_type;
  }
}

auto GCCJIT::direct_mem_lval(gcc_jit_rvalue *address, size_t const n_bytes,
                             bool const is_signed) const -> gcc_jit_lvalue * {
  // &memory[address], reinterpreted as a pointer to the accessed type
  auto *byte_lval = gcc_jit_context_new_array_access(
      context, nullptr, parent->mem_base_ptr_rval, address);
  auto *ptr = gcc_jit_context_new_cast(
      context, nullptr, gcc_jit_lvalue_get_address(byte_lval, nullptr),
      mem_ptr_type(n_bytes, is_signed));
  return gcc_jit_rvalue_dereference(ptr, nullptr);
}

auto GCCJIT::prelude(char const *block_name) -> gcc_jit_block * {
  if (!initialized) {
    init();
  }
  initialized = true;
  state_cache.begin_instruction(block_vector.size());

  // Create a new block
  auto *const block = gcc_jit_function_new_block(function, block_name);
  // Instrumentation (e.g. the performance model) before the semantics
  if (hook_ != nullptr) {
    auto *const hook = hook_;
    hook_ = nullptr;
    auto *const next =
        hook(hook_context_, *this, *cpu_, block, hook_insn_, hook_pc_);
    if (next != block) {
      // The translation continues in next, block stays the jump target
      head_ = block;
      return next;
    }
  }
  return block;
}

auto GCCJIT::head_of(gcc_jit_block *const block) -> gcc_jit_block * {
  if (head_ != nullptr) {
    auto *const head = head_;
    head_ = nullptr;
    return head;
  }
  return block;
}

auto GCCJIT::record_instruction(CPU &cpu, BlockInfo info) -> void {
  auto *const tail = info.exit_block;
#ifdef PRINT_RW
  print_reads(tail);
#endif
#ifdef PRINT_ASM
  // Optionally print ASM
  auto args = std::array{
      gcc_jit_context_new_string_literal(context,
                                         (cpu.asm_string + "\n").c_str()),
  };
  gcc_jit_block_add_eval(tail, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
#endif
#ifdef PRINT_RW
  print_write(tail);
  auto separator = std::array{
      gcc_jit_context_new_string_literal(context, "==========\n"),
  };
  gcc_jit_block_add_eval(
      tail, nullptr,
      gcc_jit_context_new_call(context, nullptr, parent->functions.jit_printf,
                               separator.size(), separator.data()));
#endif
  // Increment instruction count
  gcc_jit_block_add_assignment_op(tail, nullptr, icount, GCC_JIT_BINARY_OP_PLUS,
                                  parent->const_1_rval);

  // The instruction belongs to this block function (finalize() decides which
  // instructions are entries)
  cpu.pc_target_map.set(cpu.pc, index);
  info.target_pc = cpu.pc;
  block_vector.push_back(info);
}

auto GCCJIT::postlude_rel(CPU &cpu, gcc_jit_block *block,
                          reg_t const pc_increment, gcc_jit_block *exit_block)
    -> void {
  last_rel = true;
  last_rel_next_pc = cpu.pc + pc_increment;
  // Statements are appended to the block the instruction ends in
  record_instruction(
      cpu, BlockInfo{
               .block = head_of(block),
               .exit_block = exit_block != nullptr ? exit_block : block,
           });
}

auto GCCJIT::postlude_abs(CPU &cpu, gcc_jit_block *block,
                          gcc_jit_rvalue *const indirect_target) -> void {
  last_rel = false;
  record_instruction(cpu, BlockInfo{
                              .block = head_of(block),
                              .exit_block = block,
                              .indirect_target = indirect_target,
                          });
}

auto GCCJIT::postlude_branch(CPU &cpu, gcc_jit_block *block,
                             gcc_jit_rvalue *const taken, reg_t const pc_taken,
                             reg_t const pc_not_taken) -> void {
  last_rel = false;
  record_instruction(cpu, BlockInfo{
                              .block = head_of(block),
                              .exit_block = block,
                              .branch_block = true,
                              .taken = taken,
                              .taken_target = pc_taken,
                              .not_taken_target = pc_not_taken,
                          });
}

} // namespace gccjit