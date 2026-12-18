/**
 * @file
 * @brief Keeps values of simulator state in locals of a block function (see
 * include/jit/gccjit/state_cache.hpp).
 */

#ifndef INTERPRETED

#include <cstdint>
#include <jit/gccjit/state_cache.hpp>
#include <libgccjit.h>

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
}

auto StateCache::local(void *const address, gcc_jit_type *const type,
                       gcc_jit_type *const ptr_type, bool const written)
    -> gcc_jit_lvalue * {
  if (auto const it = index_.find(address); it != index_.end()) {
    // index_ only holds indices of values_
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    auto &entry = values_[it->second];
    entry.written = entry.written || written;
    return entry.local;
  }
  auto *const local = gcc_jit_function_new_temp(function_, nullptr, type);
  index_.emplace(address, values_.size());
  values_.push_back(Entry{
      .address = address,
      .ptr_type = ptr_type,
      .local = local,
      .written = written,
  });
  return local;
}

auto StateCache::store_block(gcc_jit_block *const next, uintptr_t const begin,
                             uintptr_t const end) -> gcc_jit_block * {
  return new_fixup(next, begin, end, false);
}

auto StateCache::load_block(gcc_jit_block *const next, uintptr_t const begin,
                            uintptr_t const end) -> gcc_jit_block * {
  return new_fixup(next, begin, end, true);
}

auto StateCache::load_all(gcc_jit_block *const block) const -> void {
  for (auto const &entry : values_) {
    gcc_jit_block_add_assignment(block, nullptr, entry.local,
                                 gcc_jit_lvalue_as_rvalue(memory(entry)));
  }
}

auto StateCache::finalize() -> void {
  for (auto const &fixup : fixups_) {
    for (auto const &entry : values_) {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      auto const value = reinterpret_cast<uintptr_t>(entry.address);
      if (value < fixup.begin || value >= fixup.end) {
        continue;
      }
      if (fixup.reload) {
        gcc_jit_block_add_assignment(fixup.block, nullptr, entry.local,
                                     gcc_jit_lvalue_as_rvalue(memory(entry)));
      } else if (entry.written) {
        // Values the function never writes still equal the memory
        gcc_jit_block_add_assignment(fixup.block, nullptr, memory(entry),
                                     gcc_jit_lvalue_as_rvalue(entry.local));
      }
    }
    gcc_jit_block_end_with_jump(fixup.block, nullptr, fixup.next);
  }
  fixups_.clear();
}

auto StateCache::new_fixup(gcc_jit_block *const next, uintptr_t const begin,
                           uintptr_t const end, bool const reload)
    -> gcc_jit_block * {
  auto *const block = gcc_jit_function_new_block(
      function_, reload ? "state_load" : "state_store");
  fixups_.push_back(Fixup{
      .block = block,
      .next = next,
      .begin = begin,
      .end = end,
      .reload = reload,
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
