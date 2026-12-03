/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides common JIT compilation functionality
 * required for all instructions.
 */

#include <architecture/riscv.hpp>
#include <array>
#include <cpu/cpu.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>

namespace gccjit {

// --- Private function definitions ---

auto GCCJIT::tb_end_block(gcc_jit_block *block) -> void {
  gcc_jit_block_add_assignment_op(block, nullptr, parent->icount_lval,
                                  GCC_JIT_BINARY_OP_PLUS,
                                  gcc_jit_lvalue_as_rvalue(icount));
}

auto GCCJIT::get_return_block() -> gcc_jit_block * {
  if (return_block_ == nullptr) {
    return_block_ = gcc_jit_function_new_block(function, "return");
    tb_end_block(return_block_);
    gcc_jit_block_end_with_void_return(return_block_, nullptr);
    // Write the cached state back before returning
    return_block_ = state_cache.store_block(return_block_);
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
  // The target loads the cached state from memory
  return state_cache.store_block(call_block);
}

// All exit blocks (return, and calls of a compiled target or of a target in
// the same batch) add the instruction count of this block function exactly
// once, so callers must not add it themselves (tb_end_block()).
auto GCCJIT::get_check_f_return_block(reg_t const pc) -> gcc_jit_block * {
  auto const target_id = cpu_->pc_target_map.find(pc);

  // If no block was found, regular return block
  if (target_id == PcTargetMap::npos) {
    return get_return_block();
  }

  // Target in the same batch, which is compiled with this block: direct call
  if (batch_targets_ != nullptr) {
    if (auto const it = batch_targets_->find(target_id);
        it != batch_targets_->end()) {
      auto arg = imm_rval(pc, false);
      return make_call_block(
          gcc_jit_context_new_call(context, nullptr, it->second, 1, &arg));
    }
  }

  // If block was found but not yet compiled, regular return block
  if (!(*tb_vector_)[target_id].is_compiled) {
    return get_return_block();
  }

  // Otherwise call the compiled block function through its address
  auto params = std::to_array({parent->types.reg_type});
  gcc_jit_type *blockfun_ptr_type = gcc_jit_context_new_function_ptr_type(
      context, nullptr, parent->types.void_type, 1, params.data(), 0);
  auto fun_ptr = (*tb_vector_)[target_id].f;
  gcc_jit_rvalue *fun_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      context, blockfun_ptr_type, reinterpret_cast<void *>(fun_ptr));
  auto args = std::to_array({imm_rval(pc, false)});
  return make_call_block(gcc_jit_context_new_call_through_ptr(
      context, nullptr, fun_ptr_rval, 1, args.data()));
}

// --- Public function definitions ---

auto GCCJIT::mem_type(size_t const n_bytes, bool const is_signed) const
    -> gcc_jit_type * {
  auto const &t = parent->types;
  switch (n_bytes) {
  case 1:
    return is_signed ? t.i8_type : t.u8_type;
  case 2:
    return is_signed ? t.i16_type : t.u16_type;
  case 4:
    return is_signed ? t.i32_type : t.u32_type;
  default:
    return is_signed ? t.i64_type : t.u64_type;
  }
}

auto GCCJIT::mem_ptr_type(size_t const n_bytes, bool const is_signed) const
    -> gcc_jit_type * {
  // Pointer types are created in the parent up front: getting the pointer type
  // of a parent type here would record a new object into the parent context
  auto const &t = parent->types;
  switch (n_bytes) {
  case 1:
    return is_signed ? t.i8_ptr_type : t.u8_ptr_type;
  case 2:
    return is_signed ? t.i16_ptr_type : t.u16_ptr_type;
  case 4:
    return is_signed ? t.i32_ptr_type : t.u32_ptr_type;
  default:
    return is_signed ? t.i64_ptr_type : t.u64_ptr_type;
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

auto GCCJIT::prelude(char const *name) -> gcc_jit_block * {
  if (!initialized) {
    init();
  }
  initialized = true;

  // Create a new block
  auto *const block = gcc_jit_function_new_block(function, name);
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

auto GCCJIT::postlude_rel(CPU &cpu, gcc_jit_block *block,
                          reg_t const pc_increment, gcc_jit_block *exit_block)
    -> void {
  // Statements are appended to the block the instruction ends in
  auto *const tail = exit_block != nullptr ? exit_block : block;
  auto *const head = head_of(block);

  // Save next PC
  last_rel = true;
  last_rel_next_pc = cpu.pc + pc_increment;

  // This needs to be a constant value, so the rval needs to be created like
  // this
  auto *pc_rval = imm_rval(cpu.pc, false);

#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {gcc_jit_context_new_string_literal(
      context, (cpu.asm_string + "\n").c_str())};
  gcc_jit_block_add_eval(tail, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  1, args));
#endif

  // Increment instruction count
  gcc_jit_block_add_assignment_op(tail, nullptr, icount, GCC_JIT_BINARY_OP_PLUS,
                                  parent->const_1_rval);

  // Add PC to target map
  cpu.pc_target_map.set(cpu.pc, index);

  // Push to vector of blocks/cases
  block_vector.push_back(BlockInfo{
      .target_pc = cpu.pc,
      .block = head,
      .exit_block = tail,
      .branch_block = false,
      .initial_taken = false,
  });
  case_vector.push_back(
      gcc_jit_context_new_case(context, pc_rval, pc_rval, head));
}

auto GCCJIT::postlude_abs(CPU &cpu, gcc_jit_block *block) -> void {

  last_rel = false;
  auto *const head = head_of(block);

  // This needs to be a constant value, so the rval needs to be created like
  // this
  auto *pc_rval = imm_rval(cpu.pc, false);

#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {gcc_jit_context_new_string_literal(
      context, (cpu.asm_string + "\n").c_str())};
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  1, args));
#endif

  // Increment instruction count
  gcc_jit_block_add_assignment_op(block, nullptr, icount,
                                  GCC_JIT_BINARY_OP_PLUS, parent->const_1_rval);

  // Add PC to target map
  cpu.pc_target_map.set(cpu.pc, index);

  // Push to vector of blocks/cases
  block_vector.push_back(BlockInfo{
      .target_pc = cpu.pc,
      .block = head,
      .exit_block = block,
      .branch_block = false,
      .initial_taken = false,
  });
  case_vector.push_back(
      gcc_jit_context_new_case(context, pc_rval, pc_rval, head));
}

auto GCCJIT::postlude_branch(CPU &cpu, gcc_jit_block *block, bool initial_taken,
                             reg_t pc_taken, reg_t pc_not_taken) -> void {

  last_rel = false;
  has_branches = true;
  auto *const head = head_of(block);

  // This needs to be a constant value, so the rval needs to be created like
  // this
  auto *pc_rval = imm_rval(cpu.pc, false);

#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {gcc_jit_context_new_string_literal(
      context, (cpu.asm_string + "\n").c_str())};
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  1, args));
#endif

  // Increment instruction count
  gcc_jit_block_add_assignment_op(block, nullptr, icount,
                                  GCC_JIT_BINARY_OP_PLUS, parent->const_1_rval);

  // Add PC to target map
  cpu.pc_target_map.set(cpu.pc, index);

  // Push to vector of blocks/cases
  block_vector.push_back(BlockInfo{
      .target_pc = cpu.pc,
      .block = head,
      .exit_block = block,
      .branch_block = true,
      .initial_taken = initial_taken,
      .taken_target = pc_taken,
      .not_taken_target = pc_not_taken,
  });
  case_vector.push_back(
      gcc_jit_context_new_case(context, pc_rval, pc_rval, head));
}

// Register + value printing

auto GCCJIT::print_write(gcc_jit_block *block, unsigned const rd) -> void {
  if (rd != zero) {
    auto *format = gcc_jit_context_new_string_literal(
        context, "Write %s <- [ 0x%x | %u | %i ]\n");
    // auto *rd_reg = imm_rval(rd, false);
    auto *rd_reg =
        gcc_jit_context_new_string_literal(context, abi_name_table[rd]);
    auto *rd_uval = reg_rval(rd);
    auto args = std::to_array({format, rd_reg, rd_uval, rd_uval, rd_uval});
    gcc_jit_block_add_eval(
        block, nullptr,
        gcc_jit_context_new_call(context, nullptr, parent->functions.jit_printf,
                                 args.size(), args.data()));
  }
}

auto GCCJIT::print_read_two(gcc_jit_block *block, unsigned const rs1,
                            unsigned const rs2) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      context, "Read x%u -> [ 0x%x | %u | %i ]\nRead "
               "x%u -> [ 0x%x | %u | %i ]\n");
  auto *rs1_reg = imm_rval(rs1, false);
  auto *rs2_reg = imm_rval(rs2, false);
  auto *rs1_uval = reg_rval(rs1);
  auto *rs2_uval = reg_rval(rs2);
  auto args = std::to_array({
      format,
      rs1_reg,
      rs1_uval,
      rs1_uval,
      rs1_uval,
      rs2_reg,
      rs2_uval,
      rs2_uval,
      rs2_uval,
  });
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_read_one(gcc_jit_block *block, unsigned const reg) -> void {
  if (reg != zero) {
    auto *format = gcc_jit_context_new_string_literal(
        context, "Read %s -> [ 0x%x | %u | %i ]\n");
    // auto *rs1_reg = imm_rval(reg, false);
    auto *rs1_reg =
        gcc_jit_context_new_string_literal(context, abi_name_table[reg]);
    auto *rs1_uval = reg_rval(reg);
    auto args = std::to_array({format, rs1_reg, rs1_uval, rs1_uval, rs1_uval});
    gcc_jit_block_add_eval(
        block, nullptr,
        gcc_jit_context_new_call(context, nullptr, parent->functions.jit_printf,
                                 args.size(), args.data()));
  }
}

auto GCCJIT::print_read_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                            gcc_jit_rvalue *mem_addr) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      context, "Read M[0x%x] -> [ 0x%x | %u | %i ]\n");
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_write_mem(gcc_jit_block *block, gcc_jit_rvalue *mem_val,
                             gcc_jit_rvalue *mem_addr) -> void {
  auto *format = gcc_jit_context_new_string_literal(
      context, "Write M[0x%x] <- [ 0x%x | %u | %i ]\n");
  auto args = std::to_array({format, mem_addr, mem_val, mem_val, mem_val});
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

auto GCCJIT::print_dash(gcc_jit_block *block) -> void {

  auto *format = gcc_jit_context_new_string_literal(context, "==========\n");
  auto args = std::to_array({format});
  gcc_jit_block_add_eval(block, nullptr,
                         gcc_jit_context_new_call(context, nullptr,
                                                  parent->functions.jit_printf,
                                                  args.size(), args.data()));
}

} // namespace gccjit