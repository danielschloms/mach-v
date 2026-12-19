/**
 * @file
 * @author Daniel Schloms
 * @brief Keeps values of simulator state in locals of a block function.
 *
 * Translated code that reads and writes the same memory locations in every
 * instruction (e.g. the timing variables of a performance model) would pay a
 * store-to-load round trip per instruction: a block function can be entered at
 * any instruction, so GCC cannot keep memory values in registers across
 * instruction boundaries on its own. StateCache gives every cached address a
 * local of the function instead:
 *   - the function's entry block loads all cached values (load_all());
 *   - every exit writes them back (store_block() in front of the exit);
 *   - around a call of a function that may access cached memory, the
 *     affected values are written back before it and reloaded after it
 *     (store_block() and load_block()).
 *
 * A store block only writes back the values that may have changed on a path
 * from an entry of the function to it: each value records the instructions
 * that write it (begin_instruction() names the instruction being translated),
 * and finalize() propagates them along the control flow between the
 * instructions. Values that are never written back are never used after
 * their load either, so GCC removes the load too. The guest registers
 * (GCCJIT::reg_rval(), reg_lval()) and the state of the performance model
 * are cached.
 *
 * The set of cached addresses is only known after the last instruction of the
 * function was translated. The store and load blocks are therefore created
 * empty, and finalize() adds their statements and terminates them.
 */

#pragma once

#ifndef INTERPRETED

#include <cstddef>
#include <cstdint>
#include <libgccjit.h>
#include <span>
#include <unordered_map>
#include <vector>

namespace gccjit {

class StateCache {
public:
  // Set up for a new block function
  auto init(gcc_jit_context *context, gcc_jit_function *function,
            gcc_jit_type *u64_type, gcc_jit_type *u64_ptr_type) -> void;

  // The following locals and blocks belong to instruction index of the
  // function (its index in GCCJIT::block_vector)
  auto begin_instruction(size_t index) -> void;

  // Local that holds the value of type at address (created on first use).
  // written: the current instruction may change it.
  auto local(void *address, gcc_jit_type *type, gcc_jit_type *ptr_type,
             bool written) -> gcc_jit_lvalue *;

  // Local that holds the uint64_t at address, written back
  auto value(uint64_t *address) -> gcc_jit_lvalue * {
    return local(address, u64_type_, u64_ptr_type_, true);
  }

  // New block that writes back the cached values in [begin, end) that may
  // have changed up to the end of the current instruction, then jumps to
  // next. Default: all of them, in front of an exit.
  auto store_block(gcc_jit_block *next, uintptr_t begin = 0,
                   uintptr_t end = UINTPTR_MAX) -> gcc_jit_block *;
  // New block that reloads the cached values in [begin, end), then jumps to
  // next (after a call that may have changed them)
  auto load_block(gcc_jit_block *next, uintptr_t begin, uintptr_t end)
      -> gcc_jit_block *;

  // Adds the loads of all cached values to block (function entry)
  auto load_all(gcc_jit_block *block) const -> void;

  // Fills and terminates the store and load blocks. Called once all
  // instructions of the function are translated. successors[i]: the
  // instructions that can follow instruction i in the function.
  auto finalize(std::span<std::vector<size_t> const> successors) -> void;

private:
  struct Fixup {
    gcc_jit_block *block;
    gcc_jit_block *next;
    uintptr_t begin;
    uintptr_t end;
    bool reload;
    size_t instruction;
  };

  struct Entry {
    void *address;
    gcc_jit_type *ptr_type;
    gcc_jit_lvalue *local;
  };

  gcc_jit_context *context_ = nullptr;
  gcc_jit_function *function_ = nullptr;
  gcc_jit_type *u64_type_ = nullptr;
  gcc_jit_type *u64_ptr_type_ = nullptr;
  // In order of first use, so the generated code is deterministic
  std::vector<Entry> values_;
  // Index into values_ by address
  std::unordered_map<void *, size_t> index_;
  std::vector<Fixup> fixups_;
  // Indices into values_ written by each instruction
  std::vector<std::vector<size_t>> written_;
  size_t instruction_ = 0;

  // changed[i][v]: value v may have changed on a path from an entry of the
  // function to the end of instruction i
  [[nodiscard]] auto
  changed_values(std::span<std::vector<size_t> const> successors) const
      -> std::vector<std::vector<bool>>;
  auto new_fixup(gcc_jit_block *next, uintptr_t begin, uintptr_t end,
                 bool reload) -> gcc_jit_block *;
  [[nodiscard]] auto memory(Entry const &entry) const -> gcc_jit_lvalue *;
};

} // namespace gccjit

#endif
