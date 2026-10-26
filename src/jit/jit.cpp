#include <architecture/riscv.hpp>
#include <cstdint>
#include <jit/jit.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>

// --- Private function declarations ---

auto register_jit_types(gcc_jit_context *context) -> JITTypes;

auto register_jit_imported_functions(gcc_jit_context *context) -> void;

// --- Public class function definitions ---

JITParent::JITParent(CPU &cpu) {
  // Create new parent context
  context = gcc_jit_context_acquire();

  // Set O3 optimization level
  gcc_jit_context_set_int_option(context, GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL,
                                 3);

  // Set -march=native, -mtune=native
  gcc_jit_context_add_driver_option(context, "-march=native");
  gcc_jit_context_add_driver_option(context, "-mtune=native");
  // gcc_jit_context_add_driver_option(context, "-Ofast");

  // Create necessary types
  types = register_jit_types(context);
  // void_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID);
  // bool_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_BOOL);
  // u8_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT8_T);
  // u16_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UNSIGNED_SHORT);
  // u32_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT32_T);
  // u64_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT64_T);
  // i64_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT64_T);
  // uintptr_type =
  //     gcc_jit_context_get_int_type(context, sizeof(uintptr_t), false);
  // const_char_ptr_type =
  //     gcc_jit_context_get_type(context, GCC_JIT_TYPE_CONST_CHAR_PTR);
  // reg_type = gcc_jit_context_get_type(context, JIT_REG_TYPE);
  // signed_reg_type = gcc_jit_context_get_type(context, JIT_SIGNED_REG_TYPE);

  // // Pointer types
  // reg_ptr_type = gcc_jit_type_get_pointer(reg_type);
  // void_ptr_type = gcc_jit_type_get_pointer(void_type);
  // u8_ptr_type = gcc_jit_type_get_pointer(u8_type);
  // u16_ptr_type = gcc_jit_type_get_pointer(u16_type);
  // u32_ptr_type = gcc_jit_type_get_pointer(u32_type);
  // u64_ptr_type = gcc_jit_type_get_pointer(u64_type);

  // Common CPU lvals & rvals
  // PC
  auto *const jit_pc_ptr =
      gcc_jit_context_new_rvalue_from_ptr(context, types.reg_ptr_type, &cpu.pc);
  jit_pc_lval = gcc_jit_rvalue_dereference(jit_pc_ptr, NULL);

  // Memory address
  jit_mem_base_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      context, types.u8_ptr_type, MMU::get_memory_pointer());
  // gcc_jit_context_new_rvalue_from_ptr(context, u8_ptr_type, cpu.memory);
  // TODO: this should probably be uintptr_type
  jit_mem_base_reg_t_rval = gcc_jit_context_new_bitcast(
      context, NULL, jit_mem_base_ptr_rval, types.u64_type);

  // Registers
  auto *const jit_register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      context, types.reg_ptr_type, cpu.registers.data());
  for (size_t i = 0; i < jit_reg_lvals.size(); ++i) {
    auto *const index_rval =
        gcc_jit_context_new_rvalue_from_long(context, types.reg_type, i);
    jit_reg_lvals[i] = gcc_jit_context_new_array_access(
        context, NULL, jit_register_ptr_rval, index_rval);
  }

  // CSRs
  csrs_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(context, types.reg_ptr_type,
                                                      cpu.csrs.data());

  // Instruction counter
  auto *jit_instruction_count_ptr = gcc_jit_context_new_rvalue_from_ptr(
      context, types.u64_ptr_type, &cpu.instruction_count);
  jit_instruction_count_lval =
      gcc_jit_rvalue_dereference(jit_instruction_count_ptr, NULL);

  // Constants
  jit_const_1_rval =
      gcc_jit_context_new_rvalue_from_long(context, types.u64_type, 1U);

  // Printf
  gcc_jit_param *param_format =
      gcc_jit_context_new_param(context, NULL, types.const_char_ptr_type, "format");
  jit_printf = gcc_jit_context_new_function(
      context, NULL, GCC_JIT_FUNCTION_IMPORTED,
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT), "printf", 1,
      &param_format, 1);

  // MMU read to register
  gcc_jit_param *param_read_to_reg_address =
      gcc_jit_context_new_param(context, NULL, types.reg_type, "read_address");
  gcc_jit_param *param_read_to_reg_dest_ptr =
      gcc_jit_context_new_param(context, NULL, types.void_ptr_type, "dest");
  gcc_jit_param *param_read_to_reg_n_bytes =
      gcc_jit_context_new_param(context, NULL, types.u32_type, "read_n_bytes");
  gcc_jit_param *param_read_to_reg_is_signed =
      gcc_jit_context_new_param(context, NULL, types.bool_type, "is_signed");
  auto params_mmu_read_to_reg =
      std::to_array({param_read_to_reg_address, param_read_to_reg_dest_ptr,
                     param_read_to_reg_n_bytes, param_read_to_reg_is_signed});
  jit_mmu_read_to_reg = gcc_jit_context_new_function(
      context, NULL, GCC_JIT_FUNCTION_IMPORTED, types.bool_type, "mmu_read_to_reg",
      params_mmu_read_to_reg.size(), params_mmu_read_to_reg.data(), false);

  // MMU write
  gcc_jit_param *param_write_address =
      gcc_jit_context_new_param(context, NULL, types.reg_type, "write_address");
  gcc_jit_param *param_src_ptr =
      gcc_jit_context_new_param(context, NULL, types.void_ptr_type, "src");
  gcc_jit_param *param_write_n_bytes =
      gcc_jit_context_new_param(context, NULL, types.u32_type, "write_n_bytes");
  auto params_mmu_write =
      std::to_array({param_write_address, param_src_ptr, param_write_n_bytes});
  jit_mmu_write = gcc_jit_context_new_function(
      context, NULL, GCC_JIT_FUNCTION_IMPORTED, types.bool_type, "mmu_write", 3,
      params_mmu_write.data(), false);

  // Compile, so children can use it
  result = gcc_jit_context_compile(context);
}

// --- Private function definitions ---

auto register_jit_types(gcc_jit_context *context) -> JITTypes {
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
          gcc_jit_context_get_int_type(context, sizeof(uintptr_t), false),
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

auto register_jit_imported_functions(gcc_jit_context *context) -> void;