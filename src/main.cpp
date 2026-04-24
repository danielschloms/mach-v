/*
Copyright (C) 2001-present by Serge Lamikhov-Center

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
*/
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <decoder/decoder.hpp>
#include <elfio/elfio.hpp>
#include <elfio/elfio_dump.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <libgccjit.h>
#include <string>

using BlockFunction = void (*)(uint64_t);

static constexpr auto n_instruction_bytes = sizeof(Instruction);

constexpr auto ram_size = 0x40000;
auto memory = std::array<uint8_t, ram_size>{0};

int main(int argc, char **argv) {
  if (argc != 2) {
    std::printf("Usage: tutorial <elf_file>\n");
    return 1;
  }

  auto elf_path = std::filesystem::path(argv[1]);
  auto entry = load_elf(elf_path, memory.data(), memory.size());
  if (entry == static_cast<uint64_t>(-1)) {
    std::printf("Womp Womp\n");
    return 1;
  }

  std::printf("Entry: 0x%08lx\n", entry);
  static constexpr uint32_t mret = 0x30200073;

  auto test_jit = JIT(0, 0);
  auto cpu = CPU(entry);

  while (cpu.pc <= memory.size() - n_instruction_bytes) {
    // Fetch instruction
    Instruction instruction = 0;
    std::memcpy(&instruction, memory.data() + cpu.pc, sizeof(Instruction));
    if (instruction == mret) {
      std::printf("MRET\n");
      break;
    }
    decode(cpu, instruction, test_jit);
  }

  for (size_t i_blk = 0; i_blk < test_jit.block_vector.size() - 1; ++i_blk) {
    // Each block (except the last one) targets the next block
    gcc_jit_block_end_with_jump(test_jit.block_vector[i_blk], NULL,
                                test_jit.block_vector[i_blk + 1]);
  }
  // Last block ends with void return
  gcc_jit_block_end_with_void_return(
      test_jit.block_vector[test_jit.block_vector.size() - 1], NULL);

  // Jump block ends witch switch
  gcc_jit_block_end_with_switch(
      test_jit.jit_jump_block, NULL, gcc_jit_param_as_rvalue(test_jit.pc_param),
      test_jit.block_vector[0], test_jit.case_vector.size(),
      test_jit.case_vector.data());

  auto block_result = gcc_jit_context_compile(test_jit.jit_context);
  if (!block_result) {
    std::printf("JIT-Compilation Error!\n");
    exit(EXIT_FAILURE);
  }
  auto block_fun_0 = reinterpret_cast<BlockFunction>(
      gcc_jit_result_get_code(block_result, "block_fun_0"));

  block_fun_0(0);

  for (size_t i = 0; i < cpu.registers.size(); ++i) {
    std::printf("X[%lu] = %u\n", i, cpu.registers[i]);
  }

  return 0;
}
