#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <decoder/decoder.hpp>
#include <decoder/riscv.hpp>
#include <jit/c_gccjit.hpp>
#include <libgccjit.h>

// --- Private function declarations ---

inline constexpr auto prelude(C_GCCJIT &jit, uint64_t const pc,
                              char const *name) -> gcc_jit_block *;

inline constexpr auto postlude(C_GCCJIT &jit, uint64_t const pc,
                               gcc_jit_block *const block,
                               char const *asm_string) -> void;

// --- Public function definitions ---

auto jit_nop(uint64_t const pc, C_GCCJIT &jit, char const *asm_string) -> void {
  // This exists solely as a jump target
  // Create a new block
  postlude(jit, pc, prelude(jit, pc, "nop"), asm_string);
}

auto jit_binary_op(RegisterFile &registers, uint32_t const rs1,
                   uint32_t const rs2, uint32_t const rd, uint64_t const pc,
                   C_GCCJIT &jit, gcc_jit_binary_op const op,
                   bool const arith_shift, char const *asm_string) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, pc, "bin");
  auto *reg_ptr_type = gcc_jit_type_get_pointer(jit.reg_type);

  // Create rvalues for register pointer, register indices, and PC
  auto *jit_register_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, reg_ptr_type, registers.data());

  auto *jit_rs1 =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rs1);
  auto *jit_rs2 =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rs2);
  auto *jit_rd =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rd);

  // Create lvalues for register
  auto *jit_rs1_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rs1);
  auto *jit_rs2_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rs2);
  auto *jit_rd_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rd);

  // Calculate result
  auto *result_type = jit.uint_type;
  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);

  if (arith_shift) {
    result_type = jit.int_type;
  }

  auto *rs2_rval = gcc_jit_lvalue_as_rvalue(jit_rs2_lval);
  auto *jit_result = gcc_jit_context_new_binary_op(
      jit.jit_context, NULL, op, result_type, rs1_rval, rs2_rval);

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(jit.jit_context, NULL, jit_result,
                                             jit.uint_type);
  }

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, pc, jit_block, asm_string);
}

auto jit_imm_binary_op(RegisterFile &registers, uint32_t const rs1,
                       uint32_t const imm, uint32_t const rd, uint64_t const pc,
                       C_GCCJIT &jit, gcc_jit_binary_op const op,
                       bool const arith_shift, char const *asm_string) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, pc, "imm_bin");

  // Create rvalues for register pointer, register indices, and PC
  auto *jit_register_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, jit.reg_ptr_type, registers.data());

  auto *jit_rs1 =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rs1);
  auto *imm_rval =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, imm);
  auto *jit_rd =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rd);

  // Create lvalues for register
  auto *jit_rs1_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rs1);
  auto *jit_rd_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rd);

  // Calculate result
  auto *result_type = jit.uint_type;
  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  if (arith_shift) {
    result_type = jit.int_type;
  }

  auto *jit_result = gcc_jit_context_new_binary_op(
      jit.jit_context, NULL, op, result_type, rs1_rval, imm_rval);

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(jit.jit_context, NULL, jit_result,
                                             jit.uint_type);
  }

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, pc, jit_block, asm_string);
}

auto jit_binary_cmp_op(RegisterFile &registers, uint32_t const rs1,
                       uint32_t const rs2, uint32_t const rd, uint64_t const pc,
                       C_GCCJIT &jit, gcc_jit_comparison const cmp_op,
                       bool const signed_op, char const *asm_string) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, pc, "bin_cmp");

  // Create rvalues for register pointer, register indices, and PC
  auto *jit_register_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, jit.reg_ptr_type, registers.data());

  auto *jit_rs1 =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rs1);
  auto *jit_rs2 =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rs2);
  auto *jit_rd =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rd);

  // Create lvalues for register
  auto *jit_rs1_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rs1);
  auto *jit_rs2_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rs2);
  auto *jit_rd_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rd);

  // Calculate result
  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  auto *rs2_rval = gcc_jit_lvalue_as_rvalue(jit_rs2_lval);

  if (signed_op) {
    rs1_rval = gcc_jit_context_new_bitcast(jit.jit_context, NULL, rs1_rval,
                                           jit.int_type);
    rs2_rval = gcc_jit_context_new_bitcast(jit.jit_context, NULL, rs2_rval,
                                           jit.int_type);
  }

  auto *jit_result = gcc_jit_context_new_comparison(jit.jit_context, NULL,
                                                    cmp_op, rs1_rval, rs2_rval);

  jit_result = gcc_jit_context_new_cast(jit.jit_context, NULL, jit_result,
                                        jit.uint_type);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, pc, jit_block, asm_string);
}

auto jit_imm_binary_cmp_op(RegisterFile &registers, uint32_t const rs1,
                           uint32_t const imm, uint32_t const rd,
                           uint64_t const pc, C_GCCJIT &jit,
                           gcc_jit_comparison const cmp_op,
                           bool const signed_op,
                           char const *asm_string) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, pc, "imm_bin_cmp");

  // Create rvalues for register pointer, register indices, and PC
  auto *jit_register_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, jit.reg_ptr_type, registers.data());

  auto *jit_rs1 =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rs1);
  auto *imm_rval =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, imm);
  auto *jit_rd =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rd);

  // Create lvalues for register
  auto *jit_rs1_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rs1);
  auto *jit_rd_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rd);

  // Calculate result
  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  if (signed_op) {
    rs1_rval = gcc_jit_context_new_bitcast(jit.jit_context, NULL, rs1_rval,
                                           jit.int_type);
    imm_rval = gcc_jit_context_new_bitcast(jit.jit_context, NULL, imm_rval,
                                           jit.int_type);
  }

  auto *jit_result = gcc_jit_context_new_comparison(jit.jit_context, NULL,
                                                    cmp_op, rs1_rval, imm_rval);

  jit_result = gcc_jit_context_new_cast(jit.jit_context, NULL, jit_result,
                                        jit.uint_type);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, pc, jit_block, asm_string);
}

// At the same PC, lui & auipc will always assign the same value to rd
auto jit_static_assignment(RegisterFile &registers, uint32_t const rd,
                           uint32_t const value, uint64_t const pc,
                           C_GCCJIT &jit, char const *asm_string) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, pc, "assign");

  // Create rvalues for register pointer, register indices, and PC
  auto *jit_register_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, jit.reg_ptr_type, registers.data());

  auto *jit_rd =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rd);

  // Create lvalues for register
  auto *jit_rd_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rd);

  // Calculate result
  auto *jit_result = gcc_jit_context_new_rvalue_from_int(jit.jit_context,
                                                         jit.uint_type, value);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, pc, jit_block, asm_string);
}

auto jit_load(RegisterFile &registers, uint8_t *memory, uint32_t const rd,
              uint32_t const address, size_t const n_bytes, uint64_t const pc,
              C_GCCJIT &jit, char const *asm_string) -> void {

  auto *jit_block = prelude(jit, pc, "load");

  // Create rvalues for register pointer, register indices, and PC
  auto *jit_register_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, jit.reg_ptr_type, registers.data());

  auto *jit_rd =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rd);

  // Create lvalues for register
  auto *jit_rd_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rd);

  // Memory access
  auto *mem_val_ptr = memory + address;
  auto *jit_mem_val_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, jit.uchar_ptr_type, mem_val_ptr);

  switch (n_bytes) {
  case 1:
    break;
  case 2:
    jit_mem_val_ptr = gcc_jit_context_new_bitcast(
        jit.jit_context, NULL, jit_mem_val_ptr, jit.ushort_ptr_type);
    break;
  case 4:
    jit_mem_val_ptr = gcc_jit_context_new_bitcast(
        jit.jit_context, NULL, jit_mem_val_ptr, jit.uint_ptr_type);
    break;
  default:
    std::printf("(C_GCCJIT) Illegal load width\n");
    std::exit(EXIT_FAILURE);
    break;
  }

  auto *jit_mem_index =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, 0);

  auto *jit_mem_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_mem_val_ptr, jit_mem_index);

  // Write initial byte to final value
  auto *jit_result = gcc_jit_lvalue_as_rvalue(jit_mem_lval);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval,
                               gcc_jit_context_new_cast(jit.jit_context, NULL,
                                                        jit_result,
                                                        jit.uint_type));

  postlude(jit, pc, jit_block, asm_string);
}

auto jit_store(RegisterFile &registers, uint8_t *memory, uint32_t const rs2,
               uint32_t const address, size_t const n_bytes, uint64_t const pc,
               C_GCCJIT &jit, char const *asm_string) -> void {

  auto *jit_block = prelude(jit, pc, "store");

  // Create rvalues for register pointer, register indices, and PC
  auto *jit_register_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, jit.reg_ptr_type, registers.data());

  auto *jit_rs2 =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, rs2);

  // Create lvalues for register
  auto *jit_rs2_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rs2);

  // Memory access
  auto *mem_val_ptr = memory + address;
  auto *jit_mem_val_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, jit.uchar_ptr_type, mem_val_ptr);
  auto *result_type = jit.uchar_type;

  switch (n_bytes) {
  case 1:
    break;
  case 2:
    result_type = jit.ushort_type;
    jit_mem_val_ptr = gcc_jit_context_new_bitcast(
        jit.jit_context, NULL, jit_mem_val_ptr, jit.ushort_ptr_type);
    break;
  case 4:
    result_type = jit.uint_type;
    jit_mem_val_ptr = gcc_jit_context_new_bitcast(
        jit.jit_context, NULL, jit_mem_val_ptr, jit.uint_ptr_type);
    break;
  default:
    std::printf("(C_GCCJIT) Illegal store width\n");
    std::exit(EXIT_FAILURE);
    break;
  }

  auto *jit_mem_index =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, jit.uint_type, 0);

  auto *jit_mem_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_mem_val_ptr, jit_mem_index);

  // Write initial byte to final value
  auto *jit_result = gcc_jit_context_new_cast(
      jit.jit_context, NULL, gcc_jit_lvalue_as_rvalue(jit_rs2_lval),
      result_type);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_mem_lval, jit_result);

  postlude(jit, pc, jit_block, asm_string);
}

// --- Private function declarations ---

inline constexpr auto prelude(C_GCCJIT &jit, uint64_t pc,
                              char const *name) -> gcc_jit_block * {
  // If this is the first instruction of the C_GCCJIT context, initialize it and
  // set first PC to this PC
  jit.first_pc |= (!jit.initialized) * pc;
  jit.initialized = true;

  // Update last pc
  jit.last_pc = pc;
  jit.n_instructions++;

  // Create a new block
  return gcc_jit_function_new_block(jit.jit_function, name);
}

inline constexpr auto
postlude(C_GCCJIT &jit, uint64_t const pc, gcc_jit_block *const block,
         [[maybe_unused]] char const *asm_string) -> void {
  auto *pc_rval =
      gcc_jit_context_new_rvalue_from_long(jit.jit_context, jit.ulong_type, pc);
#ifdef PRINT_ASM
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {
      gcc_jit_context_new_string_literal(jit.jit_context, asm_string)};
  gcc_jit_block_add_eval(
      block, NULL,
      gcc_jit_context_new_call(jit.jit_context, NULL, jit.jit_printf, 1, args));
#endif

  // Push to vector of blocks/cases
  jit.block_vector.push_back(block);
  jit.case_vector.push_back(
      gcc_jit_context_new_case(jit.jit_context, pc_rval, pc_rval, block));
}