/**
 * @file
 * @author Daniel Schloms
 * @brief Sets up the parent libgccjit context: options, types and imported
 * functions.
 */

#include <jit/gccjit/names.hpp>
#include <jit/gccjit/parent.hpp>

namespace gccjit {

// --- Private function declarations ---

auto register_types(gcc_jit_context *context) -> JITTypes;

auto register_imported_functions(gcc_jit_context *context,
                                 JITTypes const &types) -> JITImportedFunctions;

JITParent::JITParent(CPU &cpu, EntryTable &table, int const level)
    : opt_level(level), context(gcc_jit_context_acquire()),
      entry_table(&table) {
  gcc_jit_context_set_int_option(context, GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL,
                                 opt_level);

  // Set -march=native, -mtune=native
  // gcc_jit_context_add_driver_option(context, "-march=native");
  // gcc_jit_context_add_driver_option(context, "-mtune=native");
  // gcc_jit_context_add_driver_option(context, "-fuse-ld=lld");
  // gcc_jit_context_add_driver_option(context, "-Ofast");

  // Block libraries need no C runtime: they only call the simulator (through
  // pointers) and libc functions already loaded (printf, with PRINT_ASM).
  // Saves about 2 ms per compilation
  gcc_jit_context_add_driver_option(context, "-nostdlib");
  // Guest memory is one byte array, accessed through pointers to 8 to 64 bit
  // types: a store of one width may overlap a load of another
  gcc_jit_context_add_command_line_option(context, "-fno-strict-aliasing");
  // Compilation runs at about 1 ms per guest instruction, and until a block
  // is compiled it is interpreted. These passes cost about 11% of the
  // compilation time and do not make the block functions faster
  // (-fno-schedule-insns2: Zen 3 is out of order, the others find little in
  // the straight-line block code)
  for (auto const *const option :
       {"-fno-schedule-insns2", "-fno-gcse", "-fno-tree-vrp"}) {
    gcc_jit_context_add_command_line_option(context, option);
  }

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

  // Registers are cached in locals of each block function (StateCache), the
  // child contexts create their pointers

  // CSRs
  csrs_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      context, types.reg_ptr_type, cpu.csrs.data());

  // Instruction counter
  auto *jit_instruction_count_ptr = gcc_jit_context_new_rvalue_from_ptr(
      context, types.u64_ptr_type, &cpu.instruction_count);
  icount_lval = gcc_jit_rvalue_dereference(jit_instruction_count_ptr, nullptr);

  // LR/SC reservation
  reservation_valid_lval = gcc_jit_rvalue_dereference(
      gcc_jit_context_new_rvalue_from_ptr(context, types.bool_ptr_type,
                                          &cpu.reservation_valid),
      nullptr);
  reservation_address_lval = gcc_jit_rvalue_dereference(
      gcc_jit_context_new_rvalue_from_ptr(context, types.reg_ptr_type,
                                          &cpu.reservation_address),
      nullptr);

  // Constants
  const_1_rval =
      gcc_jit_context_new_rvalue_from_long(context, types.u64_type, 1U);

  // Compile, so children can use it. Last, after the types, functions and
  // values above are created in the context
  // NOLINTNEXTLINE(cppcoreguidelines-prefer-member-initializer)
  result = gcc_jit_context_compile(context);
}

// --- Private function definitions ---

auto register_types(gcc_jit_context *context) -> JITTypes {
  auto *const void_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID);
  auto *const bool_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_BOOL);
  auto *const reg_type = gcc_jit_context_get_type(context, jit_reg_type);
  auto *const u8_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT8_T);
  auto *const u16_type =
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_UINT16_T);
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
  auto *const double_type =
      gcc_jit_context_get_type(context, GCC_JIT_TYPE_DOUBLE);
  return JITTypes{
      // Numeric types
      .void_type = void_type,
      .bool_type = bool_type,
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
      .signed_reg_type = gcc_jit_context_get_type(context, jit_signed_reg_type),
      .wide_reg_type = gcc_jit_context_get_type(context, jit_wide_reg_type),
      .wide_signed_reg_type =
          gcc_jit_context_get_type(context, jit_wide_signed_reg_type),
      .double_type = double_type,
      .long_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_LONG),
      // Pointer types
      .reg_ptr_type = gcc_jit_type_get_pointer(reg_type),
      .void_ptr_type = gcc_jit_context_get_type(context, GCC_JIT_TYPE_VOID_PTR),
      .bool_ptr_type = gcc_jit_type_get_pointer(bool_type),
      .u8_ptr_type = gcc_jit_type_get_pointer(u8_type),
      .u16_ptr_type = gcc_jit_type_get_pointer(u16_type),
      .u32_ptr_type = gcc_jit_type_get_pointer(u32_type),
      .u64_ptr_type = gcc_jit_type_get_pointer(u64_type),
      .i8_ptr_type = gcc_jit_type_get_pointer(i8_type),
      .i16_ptr_type = gcc_jit_type_get_pointer(i16_type),
      .i32_ptr_type = gcc_jit_type_get_pointer(i32_type),
      .i64_ptr_type = gcc_jit_type_get_pointer(i64_type),
      .double_ptr_type = gcc_jit_type_get_pointer(double_type),
      .const_char_ptr_type =
          gcc_jit_context_get_type(context, GCC_JIT_TYPE_CONST_CHAR_PTR),
  };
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

  // MMU read to register and write, as constant function pointers
  auto read_to_reg_params = std::to_array(
      {types.reg_type, types.reg_ptr_type, types.u32_type, types.bool_type});
  auto *const read_to_reg_type = gcc_jit_context_new_function_ptr_type(
      context, nullptr, types.bool_type, read_to_reg_params.size(),
      read_to_reg_params.data(), 0);
  auto write_params =
      std::to_array({types.reg_type, types.void_ptr_type, types.u32_type});
  auto *const write_type = gcc_jit_context_new_function_ptr_type(
      context, nullptr, types.bool_type, write_params.size(),
      write_params.data(), 0);

  return JITImportedFunctions{
      .jit_printf = jit_printf,
      .builtin_expect =
          gcc_jit_context_get_builtin_function(context, "__builtin_expect"),
      // NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast)
      .mmu_read_to_reg_ptr = gcc_jit_context_new_rvalue_from_ptr(
          context, read_to_reg_type,
          reinterpret_cast<void *>(&MMU::mmu_read_to_reg)),
      .mmu_write_ptr = gcc_jit_context_new_rvalue_from_ptr(
          context, write_type, reinterpret_cast<void *>(&MMU::mmu_write)),
      // NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast)
  };
}
} // namespace gccjit