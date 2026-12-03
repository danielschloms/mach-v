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

auto StateCache::value(uint64_t *const address) -> gcc_jit_lvalue * {
  if (auto const it = index_.find(address); it != index_.end()) {
    return it->second;
  }
  auto *const local = gcc_jit_function_new_temp(function_, nullptr, u64_type_);
  values_.emplace_back(address, local);
  index_.emplace(address, local);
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
  for (auto const &[address, local] : values_) {
    gcc_jit_block_add_assignment(block, nullptr, local,
                                 gcc_jit_lvalue_as_rvalue(memory(address)));
  }
}

auto StateCache::finalize() -> void {
  for (auto const &fixup : fixups_) {
    for (auto const &[address, local] : values_) {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      auto const value = reinterpret_cast<uintptr_t>(address);
      if (value < fixup.begin || value >= fixup.end) {
        continue;
      }
      if (fixup.reload) {
        gcc_jit_block_add_assignment(fixup.block, nullptr, local,
                                     gcc_jit_lvalue_as_rvalue(memory(address)));
      } else {
        gcc_jit_block_add_assignment(fixup.block, nullptr, memory(address),
                                     gcc_jit_lvalue_as_rvalue(local));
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
  fixups_.push_back(Fixup{.block = block,
                          .next = next,
                          .begin = begin,
                          .end = end,
                          .reload = reload});
  return block;
}

auto StateCache::memory(uint64_t *const address) const -> gcc_jit_lvalue * {
  return gcc_jit_rvalue_dereference(
      gcc_jit_context_new_rvalue_from_ptr(context_, u64_ptr_type_, address),
      nullptr);
}

} // namespace gccjit

#endif
