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

inline constexpr auto postlude(C_GCCJIT &jit, CPU &cpu,
                               gcc_jit_block *const block,
                               char const *asm_string) -> void;

inline constexpr auto get_register_lval(C_GCCJIT &jit,
                                        gcc_jit_rvalue *register_ptr_rval,
                                        unsigned const reg) -> gcc_jit_lvalue *;

// --- Public function definitions ---

auto jit_nop(C_GCCJIT &jit, CPU &cpu, char const *asm_string) -> void {
  // This exists solely as a jump target
  // Create a new block
  postlude(jit, cpu, prelude(jit, cpu.pc, "nop"), asm_string);
}

auto jit_binary_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                   uint32_t const rs2, uint32_t const rd,
                   gcc_jit_binary_op const op, bool const arith_shift,
                   char const *asm_string) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "bin");

  // Create rvalues for register pointer, register indices, and PC
  auto *register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, cpu.registers.data());

  // Create lvalues for register
  auto *jit_rs1_lval = get_register_lval(jit, register_ptr_rval, rs1);
  auto *jit_rs2_lval = get_register_lval(jit, register_ptr_rval, rs2);
  auto *jit_rd_lval = get_register_lval(jit, register_ptr_rval, rd);

  // Calculate result
  auto *result_type = jit.parent->reg_type;
  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  auto *rs2_rval = gcc_jit_lvalue_as_rvalue(jit_rs2_lval);

  if (arith_shift) {
    result_type = jit.parent->signed_reg_type;
  }

  auto *jit_result = gcc_jit_context_new_binary_op(
      jit.context, NULL, op, result_type, rs1_rval, rs2_rval);

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(jit.context, NULL, jit_result,
                                             jit.parent->reg_type);
  }

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, cpu, jit_block, asm_string);
}

auto jit_imm_binary_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const imm, uint32_t const rd,
                       gcc_jit_binary_op const op, bool const arith_shift,
                       char const *asm_string) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "imm_bin");

  // Create rvalues for register pointer, register indices, and PC
  auto *register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, cpu.registers.data());

  // Create lvalues for register
  auto *jit_rs1_lval = get_register_lval(jit, register_ptr_rval, rs1);
  auto *jit_rd_lval = get_register_lval(jit, register_ptr_rval, rd);

  // Calculate result
  auto *result_type = jit.parent->reg_type;
  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  auto *imm_rval = gcc_jit_context_new_rvalue_from_int(
      jit.context, jit.parent->u32_type, imm);

  if (arith_shift) {
    result_type = jit.parent->signed_reg_type;
  }

  auto *jit_result = gcc_jit_context_new_binary_op(
      jit.context, NULL, op, result_type, rs1_rval, imm_rval);

  if (arith_shift) {
    jit_result = gcc_jit_context_new_bitcast(jit.context, NULL, jit_result,
                                             jit.parent->reg_type);
  }

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, cpu, jit_block, asm_string);
}

auto jit_binary_cmp_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const rs2, uint32_t const rd,
                       gcc_jit_comparison const cmp_op, bool const signed_op,
                       char const *asm_string) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "bin_cmp");

  // Create rvalues for register pointer, register indices, and PC
  auto *register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, cpu.registers.data());

  // Create lvalues for register
  auto *jit_rs1_lval = get_register_lval(jit, register_ptr_rval, rs1);
  auto *jit_rs2_lval = get_register_lval(jit, register_ptr_rval, rs2);
  auto *jit_rd_lval = get_register_lval(jit, register_ptr_rval, rd);

  // Calculate result
  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  auto *rs2_rval = gcc_jit_lvalue_as_rvalue(jit_rs2_lval);

  if (signed_op) {
    rs1_rval = gcc_jit_context_new_bitcast(jit.context, NULL, rs1_rval,
                                           jit.parent->signed_reg_type);
    rs2_rval = gcc_jit_context_new_bitcast(jit.context, NULL, rs2_rval,
                                           jit.parent->signed_reg_type);
  }

  auto *jit_result = gcc_jit_context_new_comparison(jit.context, NULL, cmp_op,
                                                    rs1_rval, rs2_rval);

  jit_result = gcc_jit_context_new_cast(jit.context, NULL, jit_result,
                                        jit.parent->reg_type);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, cpu, jit_block, asm_string);
}

auto jit_imm_binary_cmp_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                           uint32_t const imm, uint32_t const rd,
                           gcc_jit_comparison const cmp_op,
                           bool const signed_op, char const *asm_string)
    -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "imm_bin_cmp");

  // Create rvalues for register pointer, register indices, and PC
  auto *register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, cpu.registers.data());

  // Create lvalues for register
  auto *jit_rs1_lval = get_register_lval(jit, register_ptr_rval, rs1);
  auto *jit_rd_lval = get_register_lval(jit, register_ptr_rval, rd);

  // Calculate result
  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  auto *imm_rval = gcc_jit_context_new_rvalue_from_int(
      jit.context, jit.parent->u32_type, imm);

  if (signed_op) {
    rs1_rval = gcc_jit_context_new_bitcast(jit.context, NULL, rs1_rval,
                                           jit.parent->signed_reg_type);
    imm_rval = gcc_jit_context_new_bitcast(jit.context, NULL, imm_rval,
                                           jit.parent->signed_reg_type);
  }

  auto *jit_result = gcc_jit_context_new_comparison(jit.context, NULL, cmp_op,
                                                    rs1_rval, imm_rval);

  jit_result = gcc_jit_context_new_cast(jit.context, NULL, jit_result,
                                        jit.parent->reg_type);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, cpu, jit_block, asm_string);
}

// At the same PC, lui & auicpu.pc will always assign the same value to rd
auto jit_static_assignment(C_GCCJIT &jit, CPU &cpu, uint32_t const rd,
                           uint32_t const value, char const *asm_string)
    -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "assign");

  // Create rvalues for register pointer, register indices, and PC
  auto *register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, cpu.registers.data());

  // Create lvalues for register
  auto *jit_rd_lval = get_register_lval(jit, register_ptr_rval, rd);

  // Calculate result
  auto *jit_result = gcc_jit_context_new_rvalue_from_int(
      jit.context, jit.parent->reg_type, value);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  postlude(jit, cpu, jit_block, asm_string);
}

auto jit_load(C_GCCJIT &jit, CPU &cpu, uint32_t const rd,
              uint32_t const address, size_t const n_bytes,
              char const *asm_string) -> void {

  auto *jit_block = prelude(jit, cpu.pc, "load");

  // Create rvalues for register pointer, register indices, and PC
  auto *register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, cpu.registers.data());

  // Create lvalues for register
  auto *jit_rd_lval = get_register_lval(jit, register_ptr_rval, rd);

  // Memory access
  auto *mem_val_ptr = cpu.memory + address;
  auto *jit_mem_val_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->u8_ptr_type, mem_val_ptr);

  switch (n_bytes) {
  case 1:
    break;
  case bytes_hword:
    jit_mem_val_ptr = gcc_jit_context_new_bitcast(
        jit.context, NULL, jit_mem_val_ptr, jit.parent->u16_ptr_type);
    break;
  case bytes_word:
    jit_mem_val_ptr = gcc_jit_context_new_bitcast(
        jit.context, NULL, jit_mem_val_ptr, jit.parent->u32_ptr_type);
    break;
  default:
    std::printf("(C_GCCJIT) Illegal load width\n");
    std::exit(EXIT_FAILURE);
    break;
  }

  auto *jit_mem_index =
      gcc_jit_context_new_rvalue_from_int(jit.context, jit.parent->u32_type, 0);

  auto *jit_mem_lval = gcc_jit_context_new_array_access(
      jit.context, NULL, jit_mem_val_ptr, jit_mem_index);

  // Write initial byte to final value
  auto *jit_result = gcc_jit_lvalue_as_rvalue(jit_mem_lval);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval,
                               gcc_jit_context_new_cast(jit.context, NULL,
                                                        jit_result,
                                                        jit.parent->reg_type));

  postlude(jit, cpu, jit_block, asm_string);
}

auto jit_store(C_GCCJIT &jit, CPU &cpu, uint32_t const rs2,
               uint32_t const address, size_t const n_bytes,
               char const *asm_string) -> void {

  auto *jit_block = prelude(jit, cpu.pc, "store");

  // Create rvalues for register pointer, register indices, and PC
  auto *register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, cpu.registers.data());

  // Create lvalues for register
  auto *jit_rs2_lval = get_register_lval(jit, register_ptr_rval, rs2);

  // Memory access
  auto *mem_val_ptr = cpu.memory + address;
  auto *jit_mem_val_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->u8_ptr_type, mem_val_ptr);
  auto *result_type = jit.parent->u8_type;

  switch (n_bytes) {
  case 1:
    break;
  case 2:
    result_type = jit.parent->u16_type;
    jit_mem_val_ptr = gcc_jit_context_new_bitcast(
        jit.context, NULL, jit_mem_val_ptr, jit.parent->u16_ptr_type);
    break;
  case 4:
    result_type = jit.parent->u32_type;
    jit_mem_val_ptr = gcc_jit_context_new_bitcast(
        jit.context, NULL, jit_mem_val_ptr, jit.parent->u32_ptr_type);
    break;
  default:
    std::printf("(C_GCCJIT) Illegal store width\n");
    std::exit(EXIT_FAILURE);
    break;
  }

  auto *jit_mem_index =
      gcc_jit_context_new_rvalue_from_int(jit.context, jit.parent->u32_type, 0);

  auto *jit_mem_lval = gcc_jit_context_new_array_access(
      jit.context, NULL, jit_mem_val_ptr, jit_mem_index);

  // Write initial byte to final value
  auto *jit_result = gcc_jit_context_new_cast(
      jit.context, NULL, gcc_jit_lvalue_as_rvalue(jit_rs2_lval), result_type);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_mem_lval, jit_result);

  postlude(jit, cpu, jit_block, asm_string);
}

// --- Private function declarations ---

inline constexpr auto prelude(C_GCCJIT &jit, uint64_t pc, char const *name)
    -> gcc_jit_block * {
  // If this is the first instruction of the C_GCCJIT context, initialize it and
  // set first PC to this PC
  jit.first_pc |= (!jit.initialized) * pc;
  jit.initialized = true;

  // Update last pc
  jit.last_pc = pc;
  jit.n_instructions++;

  // Create a new block
  return gcc_jit_function_new_block(jit.function, name);
}

inline constexpr auto postlude(C_GCCJIT &jit, CPU &cpu,
                               gcc_jit_block *const block,
                               [[maybe_unused]] char const *asm_string)
    -> void {
  auto *pc_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->u64_type, cpu.pc);
#ifdef PRINT_ASM
  jit.asm_strings.push_back(asm_string);
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {
      gcc_jit_context_new_string_literal(jit.jit_context, asm_string)};
  gcc_jit_block_add_eval(block, NULL,
                         gcc_jit_context_new_call(jit.jit_context, NULL,
                                                  jit.parent->jit_printf, 1,
                                                  args));
#endif

  // Increment instruction count
  auto *jit_instruction_count_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->u64_ptr_type, &cpu.instruction_count);
  auto *jit_instruction_count_lval =
      gcc_jit_rvalue_dereference(jit_instruction_count_ptr, NULL);
  auto *new_instruction_count_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->u64_type,
      gcc_jit_lvalue_as_rvalue(jit_instruction_count_lval),
      gcc_jit_context_new_rvalue_from_long(jit.context, jit.parent->u64_type,
                                           1));
  gcc_jit_block_add_assignment(block, NULL, jit_instruction_count_lval,
                               new_instruction_count_rval);

  // Push to vector of blocks/cases
  jit.block_vector.push_back(block);
  jit.case_vector.push_back(
      gcc_jit_context_new_case(jit.context, pc_rval, pc_rval, block));
}

inline constexpr auto get_register_lval(C_GCCJIT &jit,
                                        gcc_jit_rvalue *register_ptr_rval,
                                        unsigned const reg)
    -> gcc_jit_lvalue * {
  auto *index_rval = gcc_jit_context_new_rvalue_from_int(
      jit.context, jit.parent->u32_type, reg);
  return gcc_jit_context_new_array_access(jit.context, NULL, register_ptr_rval,
                                          index_rval);
}