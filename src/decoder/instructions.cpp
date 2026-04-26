#include <cstdint>
#include <decoder/decoder.hpp>
#include <libgccjit.h>

// R-Format
auto jit_binary_op(RegisterFile &registers, uint32_t const rs1,
                   uint32_t const rs2, uint32_t const rd, uint64_t const pc,
                   JIT &jit, gcc_jit_binary_op const op) -> void {

  std::printf("(JIT) ");

  // If this is the first instruction of the JIT context, initialize it and set
  // first PC to this PC
  if (!jit.initialized) {
    //   jit.first_pc |= (!jit.initialized) * pc;
    jit.first_pc = pc;
    jit.initialized = true;
  }

  // Update last pc
  jit.last_pc = pc;

  // Create a new block
  auto *jit_block = gcc_jit_function_new_block(jit.jit_function, "s_bin_op");

  // Get required types
  auto *unsigned_type =
      gcc_jit_context_get_type(jit.jit_context, GCC_JIT_TYPE_UNSIGNED_INT);
  auto *unsigned_long_type =
      gcc_jit_context_get_type(jit.jit_context, GCC_JIT_TYPE_UNSIGNED_LONG);
  auto *int_type = gcc_jit_context_get_type(jit.jit_context, GCC_JIT_TYPE_INT);

  auto *unsigned_ptr_type = gcc_jit_type_get_pointer(unsigned_type);

  // Create rvalues for register pointer, register indices, and PC
  auto jit_register_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit.jit_context, unsigned_ptr_type, registers.data());

  auto jit_rs1 =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, unsigned_type, rs1);
  auto jit_rs2 =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, unsigned_type, rs2);
  auto jit_rd =
      gcc_jit_context_new_rvalue_from_int(jit.jit_context, unsigned_type, rd);
  auto jit_pc = gcc_jit_context_new_rvalue_from_long(jit.jit_context,
                                                     unsigned_long_type, pc);

  // Create lvalues for register
  auto jit_rs1_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rs1);
  auto jit_rs2_lval = gcc_jit_context_new_array_access(
      jit.jit_context, NULL, jit_register_ptr, jit_rs2);
  auto jit_rd_lval = gcc_jit_context_new_array_access(jit.jit_context, NULL,
                                                      jit_register_ptr, jit_rd);

  // Calculate result
  auto rs1_rval = gcc_jit_lvalue_as_rvalue(jit_rs1_lval);
  auto rs2_rval = gcc_jit_lvalue_as_rvalue(jit_rs2_lval);
  auto jit_result = gcc_jit_context_new_binary_op(
      jit.jit_context, NULL, op, unsigned_type, rs1_rval, rs2_rval);

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);

  // Push to vector of blocks/cases
  jit.block_vector.push_back(jit_block);
  jit.case_vector.push_back(
      gcc_jit_context_new_case(jit.jit_context, jit_pc, jit_pc, jit_block));
}

auto add(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] + registers[rs2];
}
auto sub(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] - registers[rs2];
}
auto logical_xor(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void {
  registers[rd] = registers[rs1] ^ registers[rs2];
}
auto logical_or(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                uint32_t rd) -> void {
  registers[rd] = registers[rs1] | registers[rs2];
}
auto logical_and(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void {
  registers[rd] = registers[rs1] & registers[rs2];
}
auto sll(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] << registers[rs2];
}
auto srl(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] >> registers[rs2];
}
auto sra(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = static_cast<int32_t>(registers[rs1]) >> registers[rs2];
}
auto slt(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = static_cast<int32_t>(registers[rs1]) <
                  static_cast<int32_t>(registers[rs2]);
}
auto sltu(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] < registers[rs2];
}
