#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <libgccjit++.h>
#include <libgccjit.h>
#include <string>
#include <type_traits>
#include <vector>

using BlockFunction = void (*)(uint64_t);
using ParamVector = std::vector<gccjit::param>;

template <typename T>
concept ValidBlockType =
    std::is_same_v<T, gccjit::block> or std::is_same_v<T, gcc_jit_block *>;

template <typename T>
concept ValidCaseType =
    std::is_same_v<T, gccjit::case_> or std::is_same_v<T, gcc_jit_case *>;

struct CPP_GCCJIT {
  // --- JIT Types ---
  gccjit::type void_type;
  gccjit::type ulong_type;
  gccjit::type int_type;

  // TODO: currently leaking context and result pointers!
  CPP_GCCJIT() = delete;
  CPP_GCCJIT(CPP_GCCJIT &x) = delete;
  CPP_GCCJIT(size_t index) : name(std::string("bf_") + std::to_string(index)) {
    context = gccjit::context::acquire();
    inner_context = context.get_inner_context();
    // Set optimization level to O3
    context.set_int_option(GCC_JIT_INT_OPTION_OPTIMIZATION_LEVEL, 3);

#ifdef NATIVE
    // Set -march=native, -mtune=native
    context.add_driver_option("-march=native");
    context.add_driver_option("-mtune=native");
#endif
    void_type = context.get_type(GCC_JIT_TYPE_VOID);
    ulong_type = context.get_type(GCC_JIT_TYPE_UNSIGNED_LONG);
    int_type = context.get_type(GCC_JIT_TYPE_INT);

    pc_param = context.new_param(ulong_type, "PC");
    auto param_vector_block = ParamVector{pc_param};
    function_block = context.new_function(GCC_JIT_FUNCTION_EXPORTED, void_type,
                                          name, param_vector_block, 0);

    jump_block = function_block.new_block("jump_block");

    // CPP_GCC_JIT printf
    auto format_param = context.new_param(
        context.get_type(GCC_JIT_TYPE_CONST_CHAR_PTR), "format");
    auto param_vector_printf = ParamVector{format_param};
    function_printf = context.new_function(GCC_JIT_FUNCTION_IMPORTED, int_type,
                                           "printf", param_vector_printf, 1);
  }

  auto compile() -> BlockFunction {
    // CPP_GCC_JIT.done is set if conditional branch / JALR was hit
    // Then we compile the context
    for (size_t i = 0; i < block_vector.size() - 1; ++i) {
      // Each block (except the last one) targets the next block
      block_vector[i].end_with_jump(block_vector[i + 1]);
    }

    // Last block ends with void return
    block_vector[block_vector.size() - 1].end_with_return();

    // Jump block ends witch switch
    jump_block.end_with_switch(pc_param.get_inner_rvalue(), block_vector[0],
                               case_vector);

    auto block_result = context.compile();

    if (!block_result) {
      std::printf("CPP_GCC_JIT-Compilation Error!\n");
      std::exit(EXIT_FAILURE);
    }

    auto f = reinterpret_cast<BlockFunction>(
        gcc_jit_result_get_code(block_result, name.c_str()));

    return f;
  }

  template <typename T>
    requires ValidBlockType<T>
  auto add_block(T block) -> void {
    if constexpr (std::is_same_v<T, gccjit::block>) {
      // C++ API
      block_vector.push_back(block);
    } else {
      // C API
      block_vector.push_back(gccjit::block(block));
    }
  }

  template <typename T>
    requires ValidCaseType<T>
  auto add_case(T jcase) -> void {
    if constexpr (std::is_same_v<T, gccjit::case_>) {
      // C++ API
      case_vector.push_back(jcase);
    } else {
      // C API
      case_vector.push_back(gccjit::case_(jcase));
    }
  }

  bool initialized = false;
  bool done = false;
  std::string name;

  uint64_t first_pc = 0;
  uint64_t last_pc = 0;
  uint64_t next_pc = 0;
  uint64_t n_instructions = 0;

  gcc_jit_context *inner_context = nullptr;
  gccjit::context context;
  gccjit::param pc_param;
  gccjit::function function_block;
  gccjit::block jump_block;

  std::vector<gccjit::block> block_vector{};
  std::vector<gccjit::case_> case_vector{};

  [[maybe_unused]] gccjit::function function_printf;
};