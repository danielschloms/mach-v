/**
 * @file
 * @author Daniel Schloms
 * @brief Types shared by the JIT and the DBT: block functions, the entry table
 * of compiled blocks, per-instruction translation info and the libgccjit
 * types.
 */

#pragma once

#include <array>
#include <cstddef>
#include <isa/traits.hpp>
#include <libgccjit.h>
#include <machine/config.hpp>
#include <memory>

namespace gccjit {

/// A compiled block, entered at the given PC
using BlockFunction = void (*)(isa::addr_t const);

/**
 * @brief The compiled block function to enter at a PC
 * (nullptr: none).
 *
 * The DBT fills it when it installs compiled blocks. Translated code chains
 * through it to jalr targets and to blocks compiled after it was finalized.
 */
struct EntryTable {
  /// PCs below limit have an entry
  static constexpr isa::addr_t limit = machine::memory_size;
  std::array<BlockFunction, limit / isa::insn_alignment>
      functions{}; ///< By PC / isa::insn_alignment

  /// Set the entry of @a pc (ignored above limit)
  auto set(isa::addr_t const pc, BlockFunction const function) -> void {
    if (pc < limit) {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access,cppcoreguidelines-pro-bounds-constant-array-index)
      functions[pc / isa::insn_alignment] = function;
    }
  }
};

/// Frees a table of make_entry_table()
struct EntryTableDeleter {
  auto operator()(EntryTable *table) const -> void; ///< std::free()
};
/// Owns an entry table
using EntryTablePtr = std::unique_ptr<EntryTable, EntryTableDeleter>;

/// An empty entry table. Its pages are only backed once they are used, which
/// std::make_unique() would do for the whole table by clearing it.
auto make_entry_table() -> EntryTablePtr;

/// A translation block known to the DBT, compiled or not
struct alignas(64) InstructionBlock {
  bool is_compiled = false; ///< Only hot (re-entered) blocks are compiled
  size_t id = 0;            ///< Index, as in CPU::pc_target_map
  double comptime = 0.0;    ///< Its share of the batch compile time, seconds
  BlockFunction f{};        ///< The exported wrapper
  gcc_jit_result *jit_result{}; ///< Shared by the batch, never released
};

/// One translated instruction of a GCCJIT block
struct BlockInfo {
  isa::addr_t target_pc = 0; ///< PC of the instruction
  /// Entry block of the instruction (jump/switch target)
  gcc_jit_block *block = nullptr;
  /// Block the instruction ends in, if its translation has control flow
  /// (nullptr: block)
  gcc_jit_block *exit_block = nullptr;
  bool branch_block = false; ///< A conditional branch
  /// Branch condition (a local), evaluated at the end of the exit block
  gcc_jit_rvalue *taken = nullptr;
  isa::addr_t taken_target = 0;     ///< Branch target
  isa::addr_t not_taken_target = 0; ///< Fall through PC of a branch
  /// jalr: the computed target (a local), chained through the entry table
  gcc_jit_rvalue *indirect_target = nullptr;
};

/// The block @a info ends in
[[nodiscard]] inline auto exit_block_of(BlockInfo const &info)
    -> gcc_jit_block * {
  return info.exit_block != nullptr ? info.exit_block : info.block;
}

/**
 * @brief libgccjit types, created in the parent context.
 *
 * libgccjit creates basic types and builtin functions in the parent context,
 * even if a child context asks for them. Those that translations use have to
 * be created at startup: later, the background compiler may read the parent.
 */
struct JITTypes {
  /// @name Numeric types
  /// wide_* are twice as wide as a register (high half of products).
  ///@{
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
  gcc_jit_type *wide_reg_type = nullptr;
  gcc_jit_type *wide_signed_reg_type = nullptr;
  gcc_jit_type *double_type = nullptr;
  gcc_jit_type *long_type = nullptr; ///< Of the host, for builtin_expect
  ///@}

  /// @name Pointer types
  ///@{
  gcc_jit_type *reg_ptr_type = nullptr;
  gcc_jit_type *void_ptr_type = nullptr;
  gcc_jit_type *bool_ptr_type = nullptr;
  gcc_jit_type *u8_ptr_type = nullptr;
  gcc_jit_type *u16_ptr_type = nullptr;
  gcc_jit_type *u32_ptr_type = nullptr;
  gcc_jit_type *u64_ptr_type = nullptr;
  gcc_jit_type *i8_ptr_type = nullptr;
  gcc_jit_type *i16_ptr_type = nullptr;
  gcc_jit_type *i32_ptr_type = nullptr;
  gcc_jit_type *i64_ptr_type = nullptr;
  gcc_jit_type *double_ptr_type = nullptr;
  gcc_jit_type *const_char_ptr_type = nullptr;
  ///@}
};

/// Functions that translated code calls
struct JITImportedFunctions {
  gcc_jit_function *jit_printf = nullptr;     ///< printf of the C library
  gcc_jit_function *builtin_expect = nullptr; ///< __builtin_expect of GCC
  /// @name Simulator functions
  /// Constant function pointers, called through the pointer so the simulator
  /// need not export them.
  ///@{
  gcc_jit_rvalue *mmu_read_to_reg_ptr = nullptr;
  gcc_jit_rvalue *mmu_write_ptr = nullptr;
  ///@}
};

} // namespace gccjit