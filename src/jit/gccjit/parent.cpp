#include <jit/gccjit/names.hpp>
#include <jit/gccjit/parent.hpp>

namespace gccjit {

// --- Private function declarations ---

auto register_types(gcc_jit_context *context) -> JITTypes;

auto register_imported_functions(gcc_jit_context *context,
                                 JITTypes const &types) -> JITImportedFunctions;

JITParent::JITParent(CPU &cpu)
    : context(gcc_jit_context_acquire()), f_lib(context) {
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
  pc_lval = gcc_jit_rvalue_dereference(jit_pc_ptr, nullptr);

  // Memory address
  direct_ranges = MMU::get_direct_access_ranges();
  mem_base_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      context, types.u8_ptr_type, MMU::get_memory_pointer());

  // TODO: this should probably be uintptr_type
  mem_base_reg_t_rval = gcc_jit_context_new_bitcast(
      context, nullptr, mem_base_ptr_rval, types.u64_type);

  // Registers
  auto *const jit_register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      context, types.reg_ptr_type, cpu.registers.data());
  for (size_t i = 0; i < reg_lvals.size(); ++i) {
    auto *const index_rval =
        gcc_jit_context_new_rvalue_from_long(context, types.reg_type, i);
    reg_lvals[i] = gcc_jit_context_new_array_access(
        context, nullptr, jit_register_ptr_rval, index_rval);
    // Precomputed, as taking the address of a parent lvalue from within a
    // child context would record a new object into the parent context
    reg_ptr_rvals[i] = gcc_jit_context_new_rvalue_from_ptr(
        context, types.reg_ptr_type, cpu.reg_ptr(i));
  }

  // CSRs
  csrs_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      context, types.reg_ptr_type, cpu.csrs.data());

  // Instruction counter
  auto *jit_instruction_count_ptr = gcc_jit_context_new_rvalue_from_ptr(
      context, types.u64_ptr_type, &cpu.instruction_count);
  icount_lval = gcc_jit_rvalue_dereference(jit_instruction_count_ptr, nullptr);

  // Constants
  const_1_rval =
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
  auto *const i8_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT8_T);
  auto *const i16_type =
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT16_T);
  auto *const i32_type =
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT32_T);
  auto *const i64_type =
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_INT64_T);
  return JITTypes{
      // Numeric types
      .void_type = void_type,
      .bool_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_BOOL),
      .u8_type = u8_type,
      .u16_type = u16_type,
      .u32_type = u32_type,
      .u64_type = u64_type,
      .i8_type = i8_type,
      .i16_type = i16_type,
      .i32_type = i32_type,
      .i64_type = i64_type,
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
      .i8_ptr_type = gcc_jit_type_get_pointer(i8_type),
      .i16_ptr_type = gcc_jit_type_get_pointer(i16_type),
      .i32_ptr_type = gcc_jit_type_get_pointer(i32_type),
      .i64_ptr_type = gcc_jit_type_get_pointer(i64_type),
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
      params_mmu_write.size(), params_mmu_write.data(), 0);

  return JITImportedFunctions{.jit_printf = jit_printf,
                              .jit_mmu_read_to_reg = jit_mmu_read_to_reg,
                              .jit_mmu_write = jit_mmu_write};
}
} // namespace gccjit