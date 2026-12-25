/**
 * @file
 * @author Daniel Schloms
 * @brief gccjit::StateCache, which keeps simulator state in locals of a block
 * function.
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

/**
 * @brief Keeps values of simulator state (guest registers, performance model
 * state) in locals of a block function.
 *
 * A block function can be entered at any instruction, so GCC cannot keep
 * memory values in registers across instructions. StateCache gives each cached
 * address a local instead:
 *   - the entry block loads all of them (load_all());
 *   - every exit writes them back (store_block());
 *   - a call that may access cached memory is surrounded by store_block() and
 *     load_block() for that memory.
 *
 * A store block writes back only values that may have changed on a path from
 * an entry to it: each value records the instructions that write it, and
 * finalize() propagates this along the control flow. Values that are never
 * written back are not used after their load either, so GCC drops the load.
 *
 * The cached addresses are known only after the last instruction, so the
 * store and load blocks are created empty and filled by finalize().
 */
class StateCache {
public:
  /// Set up for a new block function
  auto init(gcc_jit_context *context, gcc_jit_function *function,
            gcc_jit_type *u64_type, gcc_jit_type *u64_ptr_type) -> void;

  /// The following locals and blocks belong to instruction @a index
  /// (in GCCJIT::block_vector)
  auto begin_instruction(size_t index) -> void;

  /// Local that holds the @a type value at @a address (created on first use).
  /// @a written: the current instruction may change it.
  auto local(void *address, gcc_jit_type *type, gcc_jit_type *ptr_type,
             bool written) -> gcc_jit_lvalue *;

  /// local() of the uint64_t at @a address, written
  auto value(uint64_t *address) -> gcc_jit_lvalue * {
    return local(address, u64_type_, u64_ptr_type_, true);
  }

  /// New block that writes back the cached values in [begin, end) that may
  /// have changed so far, then jumps to @a next. Default: all, for an exit.
  auto store_block(gcc_jit_block *next, uintptr_t begin = 0,
                   uintptr_t end = UINTPTR_MAX) -> gcc_jit_block *;
  /// New block that writes back every cached value that any instruction
  /// changes, then jumps to @a next: for an exit that instructions share
  auto shared_store_block(gcc_jit_block *next) -> gcc_jit_block *;
  /// New block that reloads the cached values in [begin, end), then jumps to
  /// @a next (after a call that may have changed them)
  auto load_block(gcc_jit_block *next, uintptr_t begin, uintptr_t end)
      -> gcc_jit_block *;

  /// Add the loads of all cached values to @a block (function entry)
  auto load_all(gcc_jit_block *block) const -> void;

  /// Fill and terminate the store and load blocks, after the last
  /// instruction. @a successors[i]: the instructions that can follow i.
  auto finalize(std::span<std::vector<size_t> const> successors) -> void;

private:
  struct Fixup {
    gcc_jit_block *block;
    gcc_jit_block *next;
    uintptr_t begin;
    uintptr_t end;
    bool reload;
    size_t instruction; // shared: any
  };
  static constexpr size_t shared = SIZE_MAX;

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
  // written[v]: any instruction writes value v
  [[nodiscard]] auto written_values() const -> std::vector<bool>;
  auto new_fixup(gcc_jit_block *next, uintptr_t begin, uintptr_t end,
                 bool reload, size_t instruction) -> gcc_jit_block *;
  [[nodiscard]] auto memory(Entry const &entry) const -> gcc_jit_lvalue *;
};

} // namespace gccjit

#endif
