/**
 * @file
 * @author Daniel Schloms
 * @brief What a block of RISC-V instructions requires when it is entered.
 */

#include <architecture/csr.hpp>
#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <isa/block_translator.hpp>
#include <libgccjit.h>
#include <vector>

namespace isa {

auto BlockTranslator::refusals() const -> std::vector<gcc_jit_rvalue *> {
  auto conditions = std::vector<gcc_jit_rvalue *>{};
  if (required_states_ != 0) {
    auto *const states = imm_rval(required_states_, false);
    conditions.push_back(gcc_jit_context_new_comparison(
        context, nullptr, GCC_JIT_COMPARISON_NE,
        gcc_jit_context_new_binary_op(
            context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND,
            parent->types.reg_type, csr_rval(mstatus), states),
        states));
  }
  if (requires_legal_frm_) {
    constexpr reg_t frm_bits = 0xe0U; // Bits 5-7 of fcsr
    constexpr reg_t highest_legal = static_cast<reg_t>(rm_rmm) << 5U;
    auto *const mode = gcc_jit_context_new_binary_op(
        context, nullptr, GCC_JIT_BINARY_OP_BITWISE_AND, parent->types.reg_type,
        csr_rval(fcsr), imm_rval(frm_bits, false));
    conditions.push_back(
        gcc_jit_context_new_comparison(context, nullptr, GCC_JIT_COMPARISON_GT,
                                       mode, imm_rval(highest_legal, false)));
  }
  return conditions;
}

} // namespace isa
