#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <libgccjit.h>
#include <string>
#include <vector>

using RVRegister = uint32_t;
using Instruction = uint32_t;
using RegisterFile = std::array<RVRegister, 32>;

using BlockFunction = void (*)(uint64_t);

struct LightBlock {
  uint64_t next_pc = 0;
  BlockFunction f = nullptr;
};

struct InstructionBlock {
  uint64_t first_pc = 0;
  uint64_t last_pc = 0;
  uint64_t next_pc = 0;
  BlockFunction f = nullptr;
  bool contains(uint64_t pc) { return (first_pc <= pc) && (pc <= last_pc); }
};

struct CPU {
  CPU(uint64_t entry) { pc = entry; }
  RegisterFile registers{0};
  uint64_t pc = 0;
};

struct JIT {
  JIT() = delete;
  JIT(JIT &x) = delete;
  JIT(size_t index) {
    jit_name = std::string("bf_") + std::to_string(index);
    jit_context = gcc_jit_context_acquire();
    auto *void_type = gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_VOID);
    auto *ulong_type =
        gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_UNSIGNED_LONG);
    pc_param = gcc_jit_context_new_param(jit_context, NULL, ulong_type, "PC");
    jit_function = gcc_jit_context_new_function(
        jit_context, NULL, GCC_JIT_FUNCTION_EXPORTED, void_type,
        jit_name.c_str(), 1, &pc_param, 0);
    jit_jump_block = gcc_jit_function_new_block(jit_function, "jump_block");
  }

  ~JIT() {
    if (jit_context) {
      gcc_jit_context_release(jit_context);
    }
  }

  auto compile() -> BlockFunction {
    // JIT.done is set if conditional branch / JALR was hit
    // Then we compile the context
    for (size_t i_blk = 0; i_blk < block_vector.size() - 1; ++i_blk) {
      // Each block (except the last one) targets the next block
      gcc_jit_block_end_with_jump(block_vector[i_blk], NULL,
                                  block_vector[i_blk + 1]);
    }

    // Last block ends with void return
    gcc_jit_block_end_with_void_return(block_vector[block_vector.size() - 1],
                                       NULL);

    // Jump block ends witch switch
    gcc_jit_block_end_with_switch(
        jit_jump_block, NULL, gcc_jit_param_as_rvalue(pc_param),
        block_vector[0], case_vector.size(), case_vector.data());

    auto block_result = gcc_jit_context_compile(jit_context);

    if (!block_result) {
      std::printf("JIT-Compilation Error!\n");
      exit(EXIT_FAILURE);
    }

    auto f = reinterpret_cast<BlockFunction>(
        gcc_jit_result_get_code(block_result, jit_name.c_str()));

    // gcc_jit_result_release(block_result);
    return f;
  }

  std::string jit_name = "";
  uint64_t first_pc = 0;
  uint64_t last_pc = 0;
  uint64_t next_pc = 0;
  gcc_jit_param *pc_param = nullptr;
  gcc_jit_context *jit_context = nullptr;
  gcc_jit_function *jit_function = nullptr;
  gcc_jit_block *jit_jump_block = nullptr;
  std::vector<gcc_jit_block *> block_vector{};
  std::vector<gcc_jit_case *> case_vector{};

  bool initialized = false;
  bool done = false;
};

auto jit_binary_op(RegisterFile &registers, uint32_t const rs1,
                   uint32_t const rs2, uint32_t const rd, uint64_t const pc,
                   JIT &jit, gcc_jit_binary_op const op) -> void;

auto add(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto sub(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto logical_xor(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void;

auto logical_or(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                uint32_t rd) -> void;

auto logical_and(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void;

auto sll(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto srl(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto sra(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto slt(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto sltu(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto decode(CPU &cpu, Instruction const instruction, JIT &jit) -> void;
