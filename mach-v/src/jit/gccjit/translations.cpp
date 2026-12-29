/**
 * @file
 * @author Daniel Schloms
 * @brief Translation of CSR instructions, and access to the f registers.
 */

#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>

namespace gccjit {

// --- Public function definitions ---

auto GCCJIT::translate_csr(CPU &cpu, reg_t const op_bits, reg_t const src,
                           reg_t const csr, uint32_t const rd) -> void {
  auto const &types = parent->types;
  auto const is_imm = (op_bits & csr_op_imm) != 0;
  auto const kind = op_bits & ~csr_op_imm;

  // Create a new block
  auto *jit_block = prelude("csr");
#ifdef PRINT_RW
  trace_registers(jit_block, {is_imm ? zero : src}, rd);
#endif

  // An rvalue is evaluated by the statement that uses it, and rd may be the
  // same register as src: save the old CSR value, write the CSR (which reads
  // src), and assign rd last.
  auto *old_value =
      gcc_jit_function_new_local(function, nullptr, types.reg_type, "csr_old");
  gcc_jit_block_add_assignment(jit_block, nullptr, old_value, csr_rval(csr));
  auto *old_rval = gcc_jit_lvalue_as_rvalue(old_value);

  // Set and clear do not write the CSR if src is x0 or 0
  if (kind == csr_op_rw || src != 0) {
    auto *new_rval = is_imm ? imm_rval(src, false) : reg_rval(src);
    if (kind == csr_op_rs) {
      new_rval = gcc_jit_context_new_binary_op(
          context, nullptr, GCC_JIT_BINARY_OP_BITWISE_OR, types.reg_type,
          old_rval, new_rval);
    } else if (kind == csr_op_rc) {
      new_rval = gcc_jit_context_new_binary_op(
          context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, types.reg_type,
          old_rval,
          gcc_jit_context_new_unary_op(context, nullptr,
                                       GCC_JIT_UNARY_OP_BITWISE_NEGATE,
                                       types.reg_type, new_rval));
    }
    gcc_jit_block_add_assignment(jit_block, nullptr, csr_lval(csr), new_rval);
  }

  if (rd != zero) {
    gcc_jit_block_add_assignment(jit_block, nullptr, reg_lval(rd), old_rval);
  }

  postlude_rel(cpu, jit_block, 4);
}

auto GCCJIT::freg_lval(unsigned const reg) -> gcc_jit_lvalue * {
  return state_cache.local(cpu_->state.freg_ptr(reg), parent->types.double_type,
                           parent->types.double_ptr_type, true);
}

auto GCCJIT::freg_rval(unsigned const reg) -> gcc_jit_rvalue * {
  return gcc_jit_lvalue_as_rvalue(
      state_cache.local(cpu_->state.freg_ptr(reg), parent->types.double_type,
                        parent->types.double_ptr_type, false));
}

} // namespace gccjit
