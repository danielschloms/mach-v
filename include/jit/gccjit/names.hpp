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
  gcc_jit_block *block = nullptr;
  bool branch_block = false;
  bool initial_taken = false;
  reg_t taken_target = 0;
  reg_t not_taken_target = 0;
};

struct JITTypes {
  // Numeric types
  gcc_jit_type *void_type = nullptr;
  gcc_jit_type *bool_type = nullptr;
  gcc_jit_type *u8_type = nullptr;
  gcc_jit_type *u16_type = nullptr;
  gcc_jit_type *u32_type = nullptr;
  gcc_jit_type *u64_type = nullptr;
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
  gcc_jit_type *const_char_ptr_type = nullptr;
};

struct JITImportedFunctions {
  gcc_jit_function *jit_printf = nullptr;
  gcc_jit_function *jit_mmu_read_to_reg = nullptr;
  gcc_jit_function *jit_mmu_write = nullptr;
};

} // namespace gccjit