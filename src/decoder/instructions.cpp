#include <cstddef>
#include <cstdint>
#include <decoder/decoder.hpp>
#include <libgccjit.h>
// #include <libgccjit++.h>

namespace Instructions {
// R-Format
auto jit_add(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd,
             uint64_t pc, gcc_jit_context *jit_ctx,
             gcc_jit_function *jit_function) -> gcc_jit_block * {

  // Create a new block
  auto *jit_block = gcc_jit_function_new_block(jit_function, "add");

  // Get required types
  auto *unsigned_type =
      gcc_jit_context_get_type(jit_ctx, GCC_JIT_TYPE_UNSIGNED_INT);
  auto *unsigned_long_type =
      gcc_jit_context_get_type(jit_ctx, GCC_JIT_TYPE_UNSIGNED_LONG);
  auto *int_type = gcc_jit_context_get_type(jit_ctx, GCC_JIT_TYPE_INT);

  // Create rvalues for register pointer, register indices, and PC
  auto jit_register_ptr = gcc_jit_context_new_rvalue_from_ptr(
      jit_ctx, unsigned_type, registers.data());
  auto jit_rs1 =
      gcc_jit_context_new_rvalue_from_int(jit_ctx, unsigned_type, rs1);
  auto jit_rs2 =
      gcc_jit_context_new_rvalue_from_int(jit_ctx, unsigned_type, rs2);
  auto jit_rd = gcc_jit_context_new_rvalue_from_int(jit_ctx, unsigned_type, rd);
  auto jit_pc =
      gcc_jit_context_new_rvalue_from_long(jit_ctx, unsigned_long_type, pc);

  // Create lvalues for register
  auto jit_rs1_lval = gcc_jit_context_new_array_access(
      jit_ctx, NULL, jit_register_ptr, jit_rs1);
  auto jit_rs2_lval = gcc_jit_context_new_array_access(
      jit_ctx, NULL, jit_register_ptr, jit_rs2);
  auto jit_rd_lval =
      gcc_jit_context_new_array_access(jit_ctx, NULL, jit_register_ptr, jit_rd);

  // Calculate result
  auto jit_result = gcc_jit_context_new_binary_op(
      jit_ctx, NULL, GCC_JIT_BINARY_OP_PLUS, int_type,
      gcc_jit_lvalue_as_rvalue(jit_rs1_lval),
      gcc_jit_lvalue_as_rvalue(jit_rs2_lval));

  // Assign result to rd lvalue
  gcc_jit_block_add_assignment(jit_block, NULL, jit_rd_lval, jit_result);
  return jit_block;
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
} // namespace Instructions
