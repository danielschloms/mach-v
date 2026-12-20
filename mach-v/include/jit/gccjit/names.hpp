/**
 * @file
 * @author Daniel Schloms
 * @brief Types shared by the JIT and the DBT: block functions, the entry table
 * of compiled blocks, per-instruction translation info and the libgccjit
 * types.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <array>
#include <cstddef>
#include <libgccjit.h>
#include <machine/config.hpp>

namespace gccjit {

using BlockFunction = void (*)(reg_t const);

/**
 * @brief The compiled block function to enter at a PC, by PC / 2 (nullptr:
 * none). Filled with the entries of compiled blocks when the DBT installs
 * them. Translated code
 * chains through it to targets that were not compiled yet when it was
 * finalized, and to the computed targets of jalr.
 */
struct EntryTable {
  // PCs below limit have an entry
  static constexpr reg_t limit = machine::memory_size;
  std::array<BlockFunction, limit / 2> functions{};

  auto set(reg_t const pc, BlockFunction const function) -> void {
    if (pc < limit) {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access,cppcoreguidelines-pro-bounds-constant-array-index)
      functions[pc >> 1U] = function;
    }
  }
};

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
extern EntryTable entry_table;

struct alignas(64) InstructionBlock {
  // Whether the block has been compiled yet. Blocks are compiled lazily, when
  // they are first re-entered, so that cold blocks are never compiled.
  bool is_compiled = false;
  size_t id = 0;
  double comptime = 0.0;
  BlockFunction f{};
  gcc_jit_result *jit_result{};
};

struct BlockInfo {
  reg_t target_pc = 0;
  // Entry block of the instruction (jump/switch target)
  gcc_jit_block *block = nullptr;
  // Block in which the instruction ends. Only differs from block if the
  // translation contains control flow. nullptr means the same as block.
  gcc_jit_block *exit_block = nullptr;
  bool branch_block = false;
  // Branch condition (a local), evaluated at the end of the exit block
  gcc_jit_rvalue *taken = nullptr;
  reg_t taken_target = 0;
  reg_t not_taken_target = 0;
  // jalr: the computed target (a local), chained through the entry table
  gcc_jit_rvalue *indirect_target = nullptr;
};

[[nodiscard]] inline auto exit_block_of(BlockInfo const &info)
    -> gcc_jit_block * {
  return info.exit_block != nullptr ? info.exit_block : info.block;
}

struct JITTypes {
  // Numeric types
  gcc_jit_type *void_type = nullptr;
  gcc_jit_type *bool_type = nullptr;
  gcc_jit_type *u8_type = nullptr;
  gcc_jit_type *u16_type = nullptr;
  gcc_jit_type *u32_type = nullptr;
  gcc_jit_type *u64_type = nullptr;
  gcc_jit_type *i8_type = nullptr;
  gcc_jit_type *i16_type = nullptr;
  gcc_jit_type *i32_type = nullptr;
  gcc_jit_type *i64_type = nullptr;
  gcc_jit_type *uintptr_type = nullptr;
  gcc_jit_type *reg_type = nullptr;
  gcc_jit_type *signed_reg_type = nullptr;
  // Twice the width of a register (high bits of products)
  gcc_jit_type *wide_reg_type = nullptr;
  gcc_jit_type *wide_signed_reg_type = nullptr;

  // Pointer types
  gcc_jit_type *reg_ptr_type = nullptr;
  gcc_jit_type *void_ptr_type = nullptr;
  gcc_jit_type *u8_ptr_type = nullptr;
  gcc_jit_type *u16_ptr_type = nullptr;
  gcc_jit_type *u32_ptr_type = nullptr;
  gcc_jit_type *u64_ptr_type = nullptr;
  gcc_jit_type *i8_ptr_type = nullptr;
  gcc_jit_type *i16_ptr_type = nullptr;
  gcc_jit_type *i32_ptr_type = nullptr;
  gcc_jit_type *i64_ptr_type = nullptr;
  gcc_jit_type *const_char_ptr_type = nullptr;
};

struct JITImportedFunctions {
  // Imported by name from the C library
  gcc_jit_function *jit_printf = nullptr;
  // Constant function pointers into the simulator, called with
  // gcc_jit_context_new_call_through_ptr, so they need not be exported
  gcc_jit_rvalue *mmu_read_to_reg_ptr = nullptr;
  gcc_jit_rvalue *mmu_write_ptr = nullptr;
};

} // namespace gccjit