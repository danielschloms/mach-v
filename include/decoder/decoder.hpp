#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <libgccjit.h>
#include <string>

using RVRegister = uint32_t;
using RegisterFile = std::array<RVRegister, 32>;
using Instruction = uint32_t;

struct JITBlock {
  JITBlock() = delete;
  JITBlock(JITBlock &x) = delete;
  JITBlock(unsigned index, uint64_t entry_pc) {
    first_pc = entry_pc;
    jit_context = gcc_jit_context_acquire();
    auto *void_type = gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_VOID);
    auto *ulong_type =
        gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_UNSIGNED_LONG);
    auto *pc_param =
        gcc_jit_context_new_param(jit_context, NULL, ulong_type, "PC");
    jit_function = gcc_jit_context_new_function(
        jit_context, NULL, GCC_JIT_FUNCTION_EXPORTED, void_type,
        (std::string("block_fun_") + std::to_string(index)).c_str(), 1,
        &pc_param, 0);
  }
  uint64_t first_pc = 0;
  uint64_t last_pc = 0;
  gcc_jit_context *jit_context = nullptr;
  gcc_jit_function *jit_function = nullptr;
};

auto decode(uint32_t instruction, uint64_t pc) -> uint64_t;
