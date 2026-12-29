/**
 * @file
 * @author Daniel Schloms
 * @brief perf::Emitter, which emits a performance model's scheduling function
 * as libgccjit code into a translated instruction (for the generated emit_<F>()
 * functions, M2-ISA-R-Perf backend machv_jit).
 */

#pragma once

#ifndef INTERPRETED

#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <isa/traits.hpp>
#include <libgccjit.h>

class CPU;

namespace isa {
class BlockTranslator;
}

namespace perf {

class Emitter;

/// Memory a function called from model code may access (empty: none of the
/// cached state)
struct Touches {
  void const *begin = nullptr; ///< Start
  size_t size = 0;             ///< Bytes
};

/// Emits the scheduling function of an instruction (generated emit_<F>())
using EmitFn = void (*)(Emitter &, CPU &, isa::Insn, reg_t);

/// Make the JIT emit @a emit into the instruction it translates next
/// (GCCJIT::arm_instruction_hook()). Called by the generated perf::on<>().

auto arm_jit(isa::BlockTranslator &jit, EmitFn emit, isa::Insn insn, reg_t pc)
    -> void;

/**
 * @brief Builds the model code of one instruction.
 *
 * All values are uint64_t. Values used more than once go into a local
 * (local()) first, so their expression is evaluated once and in order.
 *
 * load() and store() go through the JIT's StateCache, which keeps the model
 * state in locals of the block function. A call that may access that state
 * names the memory (Touches): its cached values are written back before and
 * reloaded after the call, in blocks of their own, so the code of one
 * instruction can span several blocks (block()).
 */
class Emitter {
public:
  using Rv = gcc_jit_rvalue *; ///< A value (uint64_t)

  /// Emit into @a block of @a jit
  Emitter(isa::BlockTranslator &jit, gcc_jit_block *block);

  /// Block the next statement goes to
  [[nodiscard]] auto block() const -> gcc_jit_block * { return block_; }

  [[nodiscard]] auto constant(uint64_t value) const -> Rv; ///< A constant
  [[nodiscard]] auto ptr(void const *pointer) const
      -> Rv; ///< A pointer constant
  /// Load of a uint64_t at a fixed address (cached in a local)
  [[nodiscard]] auto load(uint64_t const *address) const -> Rv;
  /// Store of a uint64_t at a fixed address (cached in a local)
  auto store(uint64_t *address, Rv value) const -> void;
  /// TimingBuffer<n>::push of a buffer at a fixed address
  auto push(uint64_t *buffer, size_t n, Rv value) const -> void;
  /// Guest integer register, zero extended
  [[nodiscard]] auto reg(unsigned reg) const -> Rv;
  /// Write the guest registers that translated code keeps in locals back to
  /// the CPU, before a call of a function that reads them there
  auto sync_registers(CPU &cpu) -> void;
  /// Guest CSR, zero extended
  [[nodiscard]] auto csr(unsigned csr) const -> Rv;

  [[nodiscard]] auto add(Rv lhs, Rv rhs) const -> Rv; ///< lhs + rhs
  /// value - amount, saturating at 0
  [[nodiscard]] auto sat_sub(Rv value, uint64_t amount) const -> Rv;
  /// Branchless maximum; the operands must not have side effects
  [[nodiscard]] auto max(std::initializer_list<Rv> values) const -> Rv;

  /// Store @a value in a new local
  auto local(Rv value) -> Rv;
  /**
   * @brief Call a simulator function through a constant function pointer, so
   * it need not be exported. The result is stored in a local.
   *
   * The parameter types are those of the arguments (uint64_t, or void * for
   * pointers). @a touches: the memory the function may access.
   */
  template <typename... Args>
  auto call(uint64_t (*fn)(Args...), std::initializer_list<Rv> args,
            Touches touches = {}) -> Rv {
    return emit_call(
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        call_through(reinterpret_cast<void *>(fn), u64_, args), true, touches);
  }
  /// call() of a function without result
  template <typename... Args>
  auto call_void(void (*fn)(Args...), std::initializer_list<Rv> args,
                 Touches touches = {}) -> void {
    (void)emit_call(
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        call_through(reinterpret_cast<void *>(fn), void_, args), false,
        touches);
  }

private:
  isa::BlockTranslator &jit_;
  gcc_jit_context *context_;
  gcc_jit_block *block_;
  gcc_jit_type *u64_;
  gcc_jit_type *void_;

  auto call_through(void *fn, gcc_jit_type *return_type,
                    std::initializer_list<Rv> args) const -> Rv;
  auto eval(Rv value) const -> void;
  // Emits a call, with write-back and reload blocks around it if it touches
  // memory. Returns its result in a local if has_result.
  auto emit_call(Rv call, bool has_result, Touches touches) -> Rv;
};

} // namespace perf

#endif
