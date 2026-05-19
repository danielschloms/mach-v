#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <libgccjit.h>
#include <string>
#include <vector>

constexpr auto is_legal_vlen(unsigned vlen) {
  static constexpr auto min_vlen = 64U;
  static constexpr auto max_vlen = 1U << 16;
  auto const is_power_of_2 = (vlen & (vlen - 1)) == 0;
  return (vlen >= min_vlen && vlen <= max_vlen && is_power_of_2);
}

#ifdef VLEN
static constexpr auto vlen = VLEN;
#else
// Use default VLEN of 1024
static constexpr auto vlen = 1024;
#endif

static_assert(is_legal_vlen(vlen), "Illegal VLEN!");

using RVRegister = uint32_t;
using Instruction = uint32_t;
using RegisterFile = std::array<RVRegister, 32>;
using CSRFile = std::array<RVRegister, 4096>;
using VectorField = std::array<uint8_t, (vlen >> 3) * 32>;
using BlockFunction = void (*)(uint64_t);

struct LightBlock {
  uint64_t n_instructions = 0;
  uint64_t next_pc = 0;
  BlockFunction f = nullptr;
};

struct InstructionBlock {
  size_t id = 0;
  uint64_t first_pc = 0;
  uint64_t last_pc = 0;
  uint64_t next_pc = 0;
  uint64_t n_instructions = 0;
  BlockFunction f = nullptr;
  std::vector<std::string> asm_strings{};
  bool contains(uint64_t pc) { return (first_pc <= pc) && (pc <= last_pc); }
};

struct CPU {
  uint64_t pc = 0;
  uint8_t *memory = nullptr;
  size_t memory_size = 0;
  RegisterFile registers{0};
  VectorField vector_field{0};
  CSRFile csrs{0};
  CPU(uint64_t entry, uint8_t *memory_in, size_t memory_size_in) {
    pc = entry;
    memory = memory_in;
    memory_size = memory_size_in;
  }
  CPU() = delete;
};

struct JIT {
  // TODO: currently leaking context and result pointers!
  JIT() = delete;
  JIT(JIT &x) = delete;
  JIT(size_t index) {
    jit_name = std::string("bf_") + std::to_string(index);
    jit_context = gcc_jit_context_acquire();
    // Set optimization level to O3
    gcc_jit_context_set_int_option(jit_context,
                                   GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL, 3);

#ifdef NATIVE
    // Set -march=native, -mtune=native
    gcc_jit_context_add_driver_option(jit_context, "-march=native");
    gcc_jit_context_add_driver_option(jit_context, "-mtune=native");
#endif
    auto *void_type = gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_VOID);
    auto *ulong_type =
        gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_UNSIGNED_LONG);
    pc_param = gcc_jit_context_new_param(jit_context, NULL, ulong_type, "PC");
    jit_function = gcc_jit_context_new_function(
        jit_context, NULL, GCC_JIT_FUNCTION_EXPORTED, void_type,
        jit_name.c_str(), 1, &pc_param, 0);
    jit_jump_block = gcc_jit_function_new_block(jit_function, "jump_block");

    // JIT printf
    gcc_jit_type *const_char_ptr_type =
        gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_CONST_CHAR_PTR);
    gcc_jit_param *param_format = gcc_jit_context_new_param(
        jit_context, NULL, const_char_ptr_type, "format");
    jit_printf = gcc_jit_context_new_function(
        jit_context, NULL, GCC_JIT_FUNCTION_IMPORTED,
        gcc_jit_context_get_type(jit_context, GCC_JIT_TYPE_INT), "printf", 1,
        &param_format, 1);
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

    return f;
  }

  bool initialized = false;
  bool done = false;
  std::string jit_name = "";
  uint64_t first_pc = 0;
  uint64_t last_pc = 0;
  uint64_t next_pc = 0;
  uint64_t n_instructions = 0;
  gcc_jit_param *pc_param = nullptr;
  gcc_jit_context *jit_context = nullptr;
  gcc_jit_function *jit_function = nullptr;
  gcc_jit_block *jit_jump_block = nullptr;
  std::vector<gcc_jit_block *> block_vector{};
  std::vector<gcc_jit_case *> case_vector{};
  [[maybe_unused]] gcc_jit_function *jit_printf = nullptr;

  // DEBUG
  std::vector<std::string> asm_strings{};
};

auto decode(CPU &cpu, Instruction const instruction, JIT &jit) -> void;

auto jit_nop(uint64_t const pc, JIT &jit) -> void;

auto jit_binary_op(RegisterFile &registers, uint32_t const rs1,
                   uint32_t const rs2, uint32_t const rd, uint64_t const pc,
                   JIT &jit, gcc_jit_binary_op const op,
                   bool const arith_shift = false) -> void;

auto jit_imm_binary_op(RegisterFile &registers, uint32_t const rs1,
                       uint32_t const imm, uint32_t const rd, uint64_t const pc,
                       JIT &jit, gcc_jit_binary_op const op,
                       bool const arith_shift = false) -> void;

auto jit_binary_cmp_op(RegisterFile &registers, uint32_t const rs1,
                       uint32_t const rs2, uint32_t const rd, uint64_t const pc,
                       JIT &jit, gcc_jit_comparison const cmp_op,
                       bool const is_signed) -> void;

auto jit_imm_binary_cmp_op(RegisterFile &registers, uint32_t const rs1,
                           uint32_t const imm, uint32_t const rd,
                           uint64_t const pc, JIT &jit,
                           gcc_jit_comparison const cmp_op,
                           bool const is_signed) -> void;

auto jit_static_assignment(RegisterFile &registers, uint32_t const rd,
                           uint32_t const value, uint64_t const pc,
                           JIT &jit) -> void;

auto jit_load(RegisterFile &registers, uint8_t *const memory, uint32_t const rd,
              uint32_t const address, size_t const n_bytes, uint64_t const pc,
              JIT &jit) -> void;

auto jit_store(RegisterFile &registers, uint8_t *const memory,
               uint32_t const rs2, uint32_t const address, size_t const n_bytes,
               uint64_t const pc, JIT &jit) -> void;