#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>
#include <libgccjit.h>

namespace gccjit {

using BlockFunction = void (*)(reg_t const);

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