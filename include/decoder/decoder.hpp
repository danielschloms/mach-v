#pragma once

#include <array>
#include <cstdint>
#include <libgccjit.h>
#include <string>
#include <vector>

using RVRegister = uint32_t;
using Instruction = uint32_t;
using RegisterFile = std::array<RVRegister, 32>;

struct CPU {
  CPU(uint64_t entry) { pc = entry; }
  RegisterFile registers{0};
  uint64_t pc = 0;
};

struct JIT {
  JIT() = delete;
  JIT(JIT &x) = delete;
  JIT(unsigned index, uint64_t entry_pc) {
    first_pc = entry_pc;
    jit_context = gcc_jit_context_acquire();
    auto *void_type = gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_VOID);
    auto *ulong_type =
        gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_UNSIGNED_LONG);
    pc_param = gcc_jit_context_new_param(jit_context, NULL, ulong_type, "PC");
    jit_function = gcc_jit_context_new_function(
        jit_context, NULL, GCC_JIT_FUNCTION_EXPORTED, void_type,
        (std::string("block_fun_") + std::to_string(index)).c_str(), 1,
        &pc_param, 0);
    jit_jump_block = gcc_jit_function_new_block(jit_function, "jump_block");
  }

  uint64_t first_pc = 0;
  uint64_t last_pc = 0;
  gcc_jit_param *pc_param = nullptr;
  gcc_jit_context *jit_context = nullptr;
  gcc_jit_function *jit_function = nullptr;
  gcc_jit_block *jit_jump_block = nullptr;
  std::vector<gcc_jit_block *> block_vector{};
  std::vector<gcc_jit_case *> case_vector{};
};

auto jit_binary_op(RegisterFile &registers, uint32_t const rs1,
                   uint32_t const rs2, uint32_t const rd, uint64_t const pc,
                   JIT &jit, gcc_jit_binary_op const op) -> void;

auto add(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
         uint32_t rd) -> void;

auto sub(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
         uint32_t rd) -> void;

auto logical_xor(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void;

auto logical_or(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                uint32_t rd) -> void;

auto logical_and(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void;

auto sll(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
         uint32_t rd) -> void;

auto srl(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
         uint32_t rd) -> void;

auto sra(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
         uint32_t rd) -> void;

auto slt(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
         uint32_t rd) -> void;

auto sltu(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
          uint32_t rd) -> void;

auto decode(CPU &cpu, Instruction const instruction, JIT &jit) -> void;
