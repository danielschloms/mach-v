#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <decoder/decoder.hpp>
#include <decoder/riscv.hpp>
#include <jit/c_gccjit.hpp>
#include <libgccjit.h>

// --- Private function declarations ---

inline constexpr auto prelude(C_GCCJIT &jit, reg_t const pc,
                              char const *name) -> gcc_jit_block *;

inline constexpr auto postlude(C_GCCJIT &jit, CPU &cpu,
                               gcc_jit_block *block) -> void;

inline constexpr auto get_register_lval(C_GCCJIT &jit,
                                        gcc_jit_rvalue *register_ptr_rval,
                                        uint32_t const reg) -> gcc_jit_lvalue *;

inline auto jit_increment_pc(C_GCCJIT &jit, CPU &cpu, gcc_jit_block *block,
                             reg_t const increment) -> void;

// --- Public function definitions ---

auto jit_nop(C_GCCJIT &jit, CPU &cpu, reg_t const pc_increment) -> void {
  // This exists solely as a jump target
  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "nop");
  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
}

auto jit_binary_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                   uint32_t const rs2, uint32_t const rd,
                   gcc_jit_binary_op const op, bool const arith_shift,
                   reg_t const pc_increment) -> void {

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

  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
}

auto jit_imm_binary_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const imm, uint32_t const rd,
                       gcc_jit_binary_op const op, bool const arith_shift,
                       reg_t const pc_increment) -> void {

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

  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
}

auto jit_binary_cmp_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                       uint32_t const rs2, uint32_t const rd,
                       gcc_jit_comparison const cmp_op, bool const signed_op,
                       reg_t const pc_increment) -> void {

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

  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
}

auto jit_imm_binary_cmp_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                           uint32_t const imm, uint32_t const rd,
                           gcc_jit_comparison const cmp_op,
                           bool const signed_op,
                           reg_t const pc_increment) -> void {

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

  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
}

// At the same PC, lui & auicpu.pc will always assign the same value to rd
auto jit_static_assignment(C_GCCJIT &jit, CPU &cpu, uint32_t const rd,
                           reg_t const value,
                           reg_t const pc_increment) -> void {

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

  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
}

auto jit_load(C_GCCJIT &jit, CPU &cpu, uint32_t const rd, reg_t const address,
              size_t const n_bytes, reg_t const pc_increment) -> void {

  // TODO: check illegal address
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

  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
}

auto jit_store(C_GCCJIT &jit, CPU &cpu, uint32_t const rs2, reg_t const address,
               size_t const n_bytes, reg_t const pc_increment) -> void {

  // TODO: check illegal address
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

  jit_increment_pc(jit, cpu, jit_block, pc_increment);
  postlude(jit, cpu, jit_block);
}

// Doing the branch operation itself can also be JIT compiled
auto jit_branch_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rs1,
                   uint32_t const rs2, reg_t taken_offset,
                   reg_t not_taken_offset, gcc_jit_comparison const cmp_op,
                   bool const signed_op) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "branch");

  // Create rvalues for register pointer, register indices, and PC
  auto *register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, cpu.registers.data());

  // Create lvalues for register
  auto *jit_rs1_lval = get_register_lval(jit, register_ptr_rval, rs1);
  auto *jit_rs2_lval = get_register_lval(jit, register_ptr_rval, rs2);

  // Calculate branch taken or not
  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  auto *rs2_rval = gcc_jit_lvalue_as_rvalue(jit_rs2_lval);

  if (signed_op) {
    rs1_rval = gcc_jit_context_new_bitcast(jit.context, NULL, rs1_rval,
                                           jit.parent->signed_reg_type);
    rs2_rval = gcc_jit_context_new_bitcast(jit.context, NULL, rs2_rval,
                                           jit.parent->signed_reg_type);
  }

  // Get taken, !taken
  auto *jit_is_branch_taken_rval = gcc_jit_context_new_comparison(
      jit.context, NULL, cmp_op, rs1_rval, rs2_rval);

  auto *jit_is_branch_not_taken_rval = gcc_jit_context_new_unary_op(
      jit.context, NULL, GCC_JIT_UNARY_OP_LOGICAL_NEGATE,
      gcc_jit_context_get_type(jit.context, GCC_JIT_TYPE_BOOL),
      jit_is_branch_taken_rval);

  jit_is_branch_taken_rval = gcc_jit_context_new_cast(
      jit.context, NULL, jit_is_branch_taken_rval, jit.parent->reg_type);

  jit_is_branch_not_taken_rval = gcc_jit_context_new_cast(
      jit.context, NULL, jit_is_branch_not_taken_rval, jit.parent->reg_type);

  // Offset +simm or +2/+4
  auto *taken_offset_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->reg_type, taken_offset);

  auto *not_taken_offset_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->reg_type, not_taken_offset);

  // offset = taken * simm | !taken * [2, 4]
  auto *taken_final_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_MULT, jit.parent->reg_type,
      jit_is_branch_taken_rval, taken_offset_rval);

  auto *not_taken_final_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_MULT, jit.parent->reg_type,
      jit_is_branch_not_taken_rval, not_taken_offset_rval);

  auto *final_offset_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_BITWISE_OR, jit.parent->reg_type,
      taken_final_rval, not_taken_final_rval);

  // Get PC lval
  auto *jit_pc_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, &cpu.pc);
  auto *jit_pc_lval = gcc_jit_rvalue_dereference(jit_pc_ptr, NULL);
  auto *jit_pc_rval = gcc_jit_lvalue_as_rvalue(jit_pc_lval);

  // Result is new PC
  auto *branch_target = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->reg_type,
      jit_pc_rval, final_offset_rval);

  // Assign branch target to PC lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_pc_lval, branch_target);

  postlude(jit, cpu, jit_block);
}

auto jit_jalr_op(C_GCCJIT &jit, CPU &cpu, uint32_t const rd, uint32_t const rs1,
                 reg_t const simm, reg_t const pc_increment) -> void {

  // Create a new block
  auto *jit_block = prelude(jit, cpu.pc, "jalr");

  // Create rvalues for register pointer, register indices, and PC
  auto *register_ptr_rval = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, cpu.registers.data());

  // Create lvalues for register
  auto *jit_rd_lval = get_register_lval(jit, register_ptr_rval, rd);
  auto *jit_rs1_lval = get_register_lval(jit, register_ptr_rval, rs1);

  auto *rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  auto *simm_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->reg_type, simm);

  // Offset rs1 + simm
  auto *target_pc_rval =
      gcc_jit_context_new_binary_op(jit.context, NULL, GCC_JIT_BINARY_OP_PLUS,
                                    jit.parent->reg_type, rs1_rval, simm_rval);

  // Get PC lval
  auto *jit_pc_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, &cpu.pc);
  auto *jit_pc_lval = gcc_jit_rvalue_dereference(jit_pc_ptr, NULL);

  if (rd != zero) {
    // JALR, otherwise just JR
    auto *jit_pc_rval = gcc_jit_lvalue_as_rvalue(jit_pc_lval);
    auto *jit_pc_increment_rval = gcc_jit_context_new_rvalue_from_long(
        jit.context, jit.parent->reg_type, pc_increment);
    auto *jit_link_pc_rval = gcc_jit_context_new_binary_op(
        jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->reg_type,
        jit_pc_rval, jit_pc_increment_rval);
    gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval,
                                 jit_link_pc_rval);
  }

  // Assign jump target to PC lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_pc_lval, target_pc_rval);

  postlude(jit, cpu, jit_block);
}

// --- Private function declarations ---

inline constexpr auto prelude(C_GCCJIT &jit, reg_t pc,
                              char const *name) -> gcc_jit_block * {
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
                               gcc_jit_block *block) -> void {
  auto *pc_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->u64_type, cpu.pc);
#ifdef PRINT_ASM
  //   jit.asm_strings.push_back(asm_string);
  // Optionally print ASM
  gcc_jit_rvalue *args[1] = {
      gcc_jit_context_new_string_literal(jit.context, cpu.asm_string.c_str())};
  gcc_jit_block_add_eval(block, NULL,
                         gcc_jit_context_new_call(jit.context, NULL,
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

inline constexpr auto
get_register_lval(C_GCCJIT &jit, gcc_jit_rvalue *register_ptr_rval,
                  uint32_t const reg) -> gcc_jit_lvalue * {
  auto *index_rval = gcc_jit_context_new_rvalue_from_int(
      jit.context, jit.parent->u32_type, reg);
  return gcc_jit_context_new_array_access(jit.context, NULL, register_ptr_rval,
                                          index_rval);
}

inline auto jit_increment_pc(C_GCCJIT &jit, CPU &cpu, gcc_jit_block *block,
                             reg_t const increment) -> void {
  // Get PC lval, rval
  auto *jit_pc_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.context, jit.parent->reg_ptr_type, &cpu.pc);
  auto *jit_pc_lval = gcc_jit_rvalue_dereference(jit_pc_ptr, NULL);
  auto *jit_pc_rval = gcc_jit_lvalue_as_rvalue(jit_pc_lval);

  // Get increment rval
  auto *jit_increment_rval = gcc_jit_context_new_rvalue_from_long(
      jit.context, jit.parent->reg_type, increment);

  // Result is new PC
  auto *new_pc_rval = gcc_jit_context_new_binary_op(
      jit.context, NULL, GCC_JIT_BINARY_OP_PLUS, jit.parent->reg_type,
      jit_pc_rval, jit_increment_rval);

  gcc_jit_block_add_assignment(block, NULL, jit_pc_lval, new_pc_rval);
}