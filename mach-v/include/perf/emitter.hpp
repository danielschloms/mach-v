/**
 * @file
 * @brief Emits the scheduling function of a performance model as libgccjit
 * code into the block of a translated instruction. Used by the generated
 * emit_<F>() functions (M2-ISA-R-Perf, backend machv_jit).
 *
 * All values are uint64_t. Every value that is used more than once is first
 * stored in a local (local()), so its expression (e.g. a call or a load) is
 * evaluated exactly once and in order.
 */

#pragma once

#ifndef INTERPRETED

#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <libgccjit.h>

class CPU;

namespace gccjit {
class GCCJIT;
}

namespace perf {

class Emitter;

// Emits the scheduling function of an instruction (generated emit_<F>())
using EmitFn = void (*)(Emitter &, CPU &, Instruction, reg_t);

/**
 * @brief Makes the JIT emit the scheduling function emit into the block of the
 * instruction it translates next (GCCJIT::arm_instruction_hook()). Called by
 * the generated perf::on<>() while a block is recorded.
 */
auto arm_jit(gccjit::GCCJIT &jit, EmitFn emit, Instruction insn, reg_t pc)
    -> void;

class Emitter {
public:
  using Rv = gcc_jit_rvalue *;

  Emitter(gccjit::GCCJIT &jit, gcc_jit_block *block);

  // Block the next statement goes to
  [[nodiscard]] auto block() const -> gcc_jit_block * { return block_; }

  [[nodiscard]] auto constant(uint64_t value) const -> Rv;
  [[nodiscard]] auto ptr(void const *pointer) const -> Rv;
  // Load/store of a uint64_t at a fixed address
  [[nodiscard]] auto load(uint64_t const *address) const -> Rv;
  auto store(uint64_t *address, Rv value) const -> void;
  // TimingBuffer<n>::push of a buffer at a fixed address
  auto push(uint64_t *buffer, size_t n, Rv value) const -> void;
  // Guest integer register / CSR, zero extended
  [[nodiscard]] auto reg(unsigned reg) const -> Rv;
  [[nodiscard]] auto csr(unsigned csr) const -> Rv;

  [[nodiscard]] auto add(Rv lhs, Rv rhs) const -> Rv;
  // value - amount, saturating at 0
  [[nodiscard]] auto sat_sub(Rv value, uint64_t amount) const -> Rv;
  // Branchless maximum, the operands must not have side effects
  [[nodiscard]] auto max(std::initializer_list<Rv> values) const -> Rv;

  // Stores a value in a new local
  auto local(Rv value) -> Rv;
  // Calls a function of the simulator through a constant function pointer (so
  // it need not be exported). The parameter types are those of the arguments
  // (uint64_t, or void * for pointers). call() stores the result in a local.
  template <typename... Args>
  auto call(uint64_t (*fn)(Args...), std::initializer_list<Rv> args) -> Rv {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    return local(call_through(reinterpret_cast<void *>(fn), u64_, args));
  }
  template <typename... Args>
  auto call_void(void (*fn)(Args...), std::initializer_list<Rv> args) -> void {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    eval(call_through(reinterpret_cast<void *>(fn), void_, args));
  }

private:
  gccjit::GCCJIT &jit_;
  gcc_jit_context *context_;
  gcc_jit_block *block_;
  gcc_jit_type *u64_;
  gcc_jit_type *u64_ptr_;
  gcc_jit_type *void_;

  auto call_through(void *fn, gcc_jit_type *return_type,
                    std::initializer_list<Rv> args) const -> Rv;
  auto eval(Rv value) const -> void;
};

} // namespace perf

#endif
