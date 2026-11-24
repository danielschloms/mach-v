#include <architecture/riscv.hpp>
#include <cstdint>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>

namespace gccjit {

// --- Private function declarations ---

auto register_types(gcc_jit_context *context) -> JITTypes;

auto register_imported_functions(gcc_jit_context *context,
                                 JITTypes const &types) -> JITImportedFunctions;

// --- Public class function definitions ---

JITParent::JITParent(CPU &cpu) : context(gcc_jit_context_acquire()) {
  // Create new parent context

  // Set O3 optimization level
  gcc_jit_context_set_int_option(context, GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL,
                                 3);

  // Set -march=native, -mtune=native
  gcc_jit_context_add_driver_option(context, "-march=native");
  gcc_jit_context_add_driver_option(context, "-mtune=native");
  // gcc_jit_context_add_driver_option(context, "-Ofast");

  // Create necessary types
  types = register_types(context);
  functions = register_imported_functions(context, types);

  // Common CPU lvals & rvals
  // PC
  auto *const jit_pc_ptr =
      gcc_jit_context_new_rvalue_from_ptr(context, types.reg_ptr_type, &cpu.pc);
  jit_pc_lval = gcc_jit_rvalue_dereference(jit_pc_ptr, nullptr);

  // Memory address
  jit_mem_base_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      context, types.u8_ptr_type, MMU::get_memory_pointer());
  // gcc_jit_context_new_rvalue_from_ptr(context, u8_ptr_type, cpu.memory);
  // TODO: this should probably be uintptr_type
  jit_mem_base_reg_t_rval = gcc_jit_context_new_bitcast(
      context, nullptr, jit_mem_base_ptr_rval, types.u64_type);

  // Registers
  auto *const jit_register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      context, types.reg_ptr_type, cpu.registers.data());
  for (size_t i = 0; i < jit_reg_lvals.size(); ++i) {
    auto *const index_rval =
        gcc_jit_context_new_rvalue_from_long(context, types.reg_type, i);
    jit_reg_lvals[i] = gcc_jit_context_new_array_access(
        context, nullptr, jit_register_ptr_rval, index_rval);
  }

  // CSRs
  csrs_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      context, types.reg_ptr_type, cpu.csrs.data());

  // Instruction counter
  auto *jit_instruction_count_ptr = gcc_jit_context_new_rvalue_from_ptr(
      context, types.u64_ptr_type, &cpu.instruction_count);
  jit_instruction_count_lval =
      gcc_jit_rvalue_dereference(jit_instruction_count_ptr, nullptr);

  // Constants
  jit_const_1_rval =
      gcc_jit_context_new_rvalue_from_long(context, types.u64_type, 1U);

  // Compile, so children can use it
  result = gcc_jit_context_compile(context);
}

// --- Private function definitions ---

auto register_types(gcc_jit_context *context) -> JITTypes {
  auto *const void_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID);
  auto *const reg_type = gcc_jit_context_get_type(context, JIT_REG_TYPE);
  auto *const u8_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT8_T);
  auto *const u16_type =
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_UNSIGNED_SHORT);
  auto *const u32_type =
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT32_T);
  auto *const u64_type =
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT64_T);
  return JITTypes{
      // Numeric types
      .void_type = void_type,
      .bool_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_BOOL),
      .u8_type = u8_type,
      .u16_type = u16_type,
      .u32_type = u32_type,
      .u64_type = u64_type,
      .i64_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT64_T),
      .uintptr_type =
          gcc_jit_context_get_int_type(context, sizeof(uintptr_t), 0),
      .reg_type = reg_type,
      .signed_reg_type = gcc_jit_context_get_type(context, JIT_SIGNED_REG_TYPE),
      // Pointer types
      .reg_ptr_type = gcc_jit_type_get_pointer(reg_type),
      .void_ptr_type = gcc_jit_type_get_pointer(void_type),
      .u8_ptr_type = gcc_jit_type_get_pointer(u8_type),
      .u16_ptr_type = gcc_jit_type_get_pointer(u16_type),
      .u32_ptr_type = gcc_jit_type_get_pointer(u32_type),
      .u64_ptr_type = gcc_jit_type_get_pointer(u64_type),
      .const_char_ptr_type =
          gcc_jit_context_get_type(context, GCC_JIT_TYPE_CONST_CHAR_PTR)};
}

auto register_imported_functions(gcc_jit_context *const context,
                                 JITTypes const &types)
    -> JITImportedFunctions {

  // Printf
  gcc_jit_param *param_format = gcc_jit_context_new_param(
      context, nullptr, types.const_char_ptr_type, "format");
  auto *const jit_printf = gcc_jit_context_new_function(
      context, nullptr, GCC_JIT_FUNCTION_IMPORTED,
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT), "printf", 1,
      &param_format, 1);

  // MMU read to register
  gcc_jit_param *param_read_to_reg_address = gcc_jit_context_new_param(
      context, nullptr, types.reg_type, "read_address");
  gcc_jit_param *param_read_to_reg_dest_ptr =
      gcc_jit_context_new_param(context, nullptr, types.reg_ptr_type, "dest");
  gcc_jit_param *param_read_to_reg_n_bytes = gcc_jit_context_new_param(
      context, nullptr, types.u32_type, "read_n_bytes");
  gcc_jit_param *param_read_to_reg_is_signed =
      gcc_jit_context_new_param(context, nullptr, types.bool_type, "is_signed");
  auto params_mmu_read_to_reg =
      std::to_array({param_read_to_reg_address, param_read_to_reg_dest_ptr,
                     param_read_to_reg_n_bytes, param_read_to_reg_is_signed});
  auto *const jit_mmu_read_to_reg = gcc_jit_context_new_function(
      context, nullptr, GCC_JIT_FUNCTION_IMPORTED, types.bool_type,
      "mmu_read_to_reg", params_mmu_read_to_reg.size(),
      params_mmu_read_to_reg.data(), 0);

  // MMU write
  gcc_jit_param *param_write_address = gcc_jit_context_new_param(
      context, nullptr, types.reg_type, "write_address");
  gcc_jit_param *param_src_ptr =
      gcc_jit_context_new_param(context, nullptr, types.void_ptr_type, "src");
  gcc_jit_param *param_write_n_bytes = gcc_jit_context_new_param(
      context, nullptr, types.u32_type, "write_n_bytes");
  auto params_mmu_write =
      std::to_array({param_write_address, param_src_ptr, param_write_n_bytes});
  auto *const jit_mmu_write = gcc_jit_context_new_function(
      context, nullptr, GCC_JIT_FUNCTION_IMPORTED, types.bool_type, "mmu_write",
      3, params_mmu_write.data(), 0);

  return JITImportedFunctions{.jit_printf = jit_printf,
                              .jit_mmu_read_to_reg = jit_mmu_read_to_reg,
                              .jit_mmu_write = jit_mmu_write};
}

auto GCCJIT::handle_branch_chaining(BlockInfo const &block_info) -> bool {
  auto const taken_target_pc = block_info.taken_target;
  auto const not_taken_target_pc = block_info.not_taken_target;

  auto *jit_branch_taken_rval = gcc_jit_context_new_comparison(
      context, nullptr, GCC_JIT_COMPARISON_EQ, pc_rval(),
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
        block_info.block, nullptr, jit_branch_taken_rval,
        found_taken_target ? block_vector[taken_target_index].block
                           : get_return_block(),
        found_not_taken_target ? block_vector[not_taken_target_index].block
                               : get_return_block());
    return true;
  }
  return false;
}

auto GCCJIT::compile() -> InstructionBlock {
  if (block_vector.empty()) {
    std::println("[JIT] Error, compile() called with empty block_vector");
    std::exit(EXIT_FAILURE);
  }

  auto const start = std::chrono::steady_clock::now();
  for (size_t i = 0; i < 32; ++i) {
    gcc_jit_block_add_assignment(jump_block, nullptr, guest_regs[i],
                                 reg_rval(i));
  }

  for (size_t i_blk = 0; i_blk + 1 < block_vector.size(); ++i_blk) {
    if (!block_vector[i_blk].branch_block) {
      // Non-branch blocks (except the last one) target the next block
      gcc_jit_block_end_with_jump(block_vector[i_blk].block, nullptr,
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
  auto const end_branch = last_block_info.branch_block;
  if (end_branch) {
    auto const self_chain = handle_branch_chaining(block_vector.back());
    if (!self_chain) {
      // Self chaining happens in handle_branch_chaining()
      // No chain -> handle here
      tb_end_block(last_block_info.block);
      gcc_jit_block_end_with_void_return(last_block_info.block, nullptr);
    }
  } else {
    // Last block is relative jump (either regular increment or JAL)
    if (last_rel) {
      // For relative jumps PC only has to be written if we exit
      gcc_jit_block_add_assignment(
          last_block_info.block, nullptr, parent->jit_pc_lval,
          gcc_jit_context_new_rvalue_from_long(context, parent->types.reg_type,
                                               last_rel_next_pc));
    }

    // Otherwise end with void return
    tb_end_block(last_block_info.block);
    gcc_jit_block_end_with_void_return(last_block_info.block, nullptr);
  }

  // Jump block loads CPU registers into local registers
  for (size_t i = 0; i < 32; ++i) {
    if (!dirty[i]) {
      continue;
    }
    gcc_jit_block_add_assignment(jump_block, nullptr, guest_regs[i],
                                 reg_rval(i));
  }
  gcc_jit_block_add_assignment(
      jump_block, nullptr, icount,
      gcc_jit_context_new_rvalue_from_long(context, parent->types.u64_type, 0));

  // Jump block ends witch switch
  gcc_jit_block_end_with_switch(
      jump_block, nullptr, gcc_jit_param_as_rvalue(pc_param),
      block_vector[0].block, case_vector.size(), case_vector.data());

  auto *block_result = gcc_jit_context_compile(context);
  gcc_jit_context_release(context);

  if (block_result == nullptr) {
    std::println("[JIT] Error, compilation failed");
    std::exit(EXIT_FAILURE);
  }

  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  auto fun = reinterpret_cast<BlockFunction>(
      gcc_jit_result_get_code(block_result, name.c_str()));

  auto const elapsed =
      std::chrono::duration<double>{std::chrono::steady_clock::now() - start}
          .count();
  return InstructionBlock{
      .is_compiled = true,
      .id = index,
      .comptime = elapsed,
      .f = fun,
      .jit_result = block_result,
  };
}
} // namespace gccjit