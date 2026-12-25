/**
 * @file
 * @author Daniel Schloms
 * @brief Keeps values of simulator state in locals of a block function (see
 * include/jit/gccjit/state_cache.hpp).
 */

#ifndef INTERPRETED

#include <cstddef>
#include <cstdint>
#include <jit/gccjit/state_cache.hpp>
#include <libgccjit.h>
#include <ranges>
#include <span>
#include <vector>

namespace gccjit {

auto StateCache::init(gcc_jit_context *const context,
                      gcc_jit_function *const function,
                      gcc_jit_type *const u64_type,
                      gcc_jit_type *const u64_ptr_type) -> void {
  context_ = context;
  function_ = function;
  u64_type_ = u64_type;
  u64_ptr_type_ = u64_ptr_type;
  values_.clear();
  index_.clear();
  fixups_.clear();
  written_.clear();
  begin_instruction(0);
}

auto StateCache::begin_instruction(size_t const index) -> void {
  instruction_ = index;
  if (written_.size() <= index) {
    written_.resize(index + 1);
  }
}

auto StateCache::local(void *const address, gcc_jit_type *const type,
                       gcc_jit_type *const ptr_type, bool const written)
    -> gcc_jit_lvalue * {
  auto [it, inserted] = index_.try_emplace(address, values_.size());
  if (inserted) {
    values_.push_back(Entry{
        .address = address,
        .ptr_type = ptr_type,
        .local = gcc_jit_function_new_temp(function_, nullptr, type),
    });
  }
  if (written) {
    // begin_instruction() sized written_
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    written_[instruction_].push_back(it->second);
  }
  // index_ only holds indices of values_
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
  return values_[it->second].local;
}

auto StateCache::store_block(gcc_jit_block *const next, uintptr_t const begin,
                             uintptr_t const end) -> gcc_jit_block * {
  return new_fixup(next, begin, end, false, instruction_);
}

auto StateCache::shared_store_block(gcc_jit_block *const next)
    -> gcc_jit_block * {
  return new_fixup(next, 0, UINTPTR_MAX, false, shared);
}

auto StateCache::load_block(gcc_jit_block *const next, uintptr_t const begin,
                            uintptr_t const end) -> gcc_jit_block * {
  return new_fixup(next, begin, end, true, instruction_);
}

auto StateCache::load_all(gcc_jit_block *const block) const -> void {
  for (auto const &entry : values_) {
    gcc_jit_block_add_assignment(block, nullptr, entry.local,
                                 gcc_jit_lvalue_as_rvalue(memory(entry)));
  }
}

auto StateCache::changed_values(
    std::span<std::vector<size_t> const> const successors) const
    -> std::vector<std::vector<bool>> {
  // Entries start with nothing changed, so it is the least solution of
  // changed[s] >= changed[i] for every successor s of instruction i
  auto changed = std::vector<std::vector<bool>>(
      written_.size(), std::vector<bool>(values_.size(), false));
  for (auto &&[row, written] : std::views::zip(changed, written_)) {
    for (auto const value : written) {
      row.at(value) = true;
    }
  }
  for (auto updated = true; updated;) {
    updated = false;
    for (auto &&[from, next] : std::views::zip(changed, successors)) {
      for (auto const successor : next) {
        for (auto &&[changed_before, changed_after] :
             std::views::zip(from, changed.at(successor))) {
          if (changed_before && !changed_after) {
            changed_after = true;
            updated = true;
          }
        }
      }
    }
  }
  return changed;
}

auto StateCache::written_values() const -> std::vector<bool> {
  auto written = std::vector<bool>(values_.size(), false);
  for (auto const index : written_ | std::views::join) {
    written.at(index) = true;
  }
  return written;
}

auto StateCache::finalize(std::span<std::vector<size_t> const> successors)
    -> void {
  auto const changed = changed_values(successors);
  auto const written = written_values();
  for (auto const &fixup : fixups_) {
    auto const &to_store =
        fixup.instruction == shared ? written : changed.at(fixup.instruction);
    for (auto const &[index, entry] : std::views::enumerate(values_)) {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      auto const address = reinterpret_cast<uintptr_t>(entry.address);
      if (address < fixup.begin || address >= fixup.end) {
        continue;
      }
      if (fixup.reload) {
        gcc_jit_block_add_assignment(fixup.block, nullptr, entry.local,
                                     gcc_jit_lvalue_as_rvalue(memory(entry)));
      } else if (to_store.at(static_cast<size_t>(index))) {
        // Values that did not change still equal the memory
        gcc_jit_block_add_assignment(fixup.block, nullptr, memory(entry),
                                     gcc_jit_lvalue_as_rvalue(entry.local));
      }
    }
    gcc_jit_block_end_with_jump(fixup.block, nullptr, fixup.next);
  }
  fixups_.clear();
}

auto StateCache::new_fixup(gcc_jit_block *const next, uintptr_t const begin,
                           uintptr_t const end, bool const reload,
                           size_t const instruction) -> gcc_jit_block * {
  auto *const block = gcc_jit_function_new_block(
      function_, reload ? "state_load" : "state_store");
  fixups_.push_back(Fixup{
      .block = block,
      .next = next,
      .begin = begin,
      .end = end,
      .reload = reload,
      .instruction = instruction,
  });
  return block;
}

auto StateCache::memory(Entry const &entry) const -> gcc_jit_lvalue * {
  return gcc_jit_rvalue_dereference(
      gcc_jit_context_new_rvalue_from_ptr(context_, entry.ptr_type,
                                          entry.address),
      nullptr);
}

} // namespace gccjit

#endif
