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
#include <unordered_map>
#include <vector>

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

  auto test_jit = JIT(0);

  size_t jit_index = 0;
  auto cpu = CPU(entry);
  auto current_jit = JIT(jit_index);
  auto instruction_block_vector = std::vector<InstructionBlock>{};
  auto pc_func_map = std::unordered_map<uint64_t, LightBlock>{};

  while (cpu.pc <= memory.size() - n_instruction_bytes) {
    // Fetch instruction
    Instruction instruction = 0;
    std::memcpy(&instruction, memory.data() + cpu.pc, sizeof(Instruction));
    if (instruction == mret) {
      std::printf("MRET\n");
      break;
    }

    if (pc_func_map.contains(cpu.pc)) {
      // If instruction block function is found in map, call it, set the PC to
      // the next PC after the block, and continue
      // std::printf("Map hit!\n");
      auto const light_block = pc_func_map[cpu.pc];
      light_block.f(cpu.pc);
      cpu.pc = light_block.next_pc;
      continue;
    }

    auto block_found = false;
    for (auto &&block : instruction_block_vector) {
      // Check the instruction block vector
      if (block.contains(cpu.pc)) {
        // std::printf("Block found!\n");
        // This PC was used as a branch target, good chance it is used again
        // so add it to a map
        pc_func_map[cpu.pc] = {.next_pc = block.next_pc, .f = block.f};
        block.f(cpu.pc);
        cpu.pc = block.next_pc;
        block_found = true;
        break;
      }
    }
    if (block_found) {
      continue;
    }

    // No block found? Decode
    decode(cpu, instruction, current_jit);

    if (current_jit.done) {

      instruction_block_vector.push_back({.first_pc = current_jit.first_pc,
                                          .last_pc = current_jit.last_pc,
                                          .next_pc = current_jit.next_pc,
                                          .f = current_jit.compile()});

      // Create new JIT context
      current_jit = JIT(++jit_index);
    }
  }

  for (size_t i = 0; i < cpu.registers.size(); ++i) {
    std::printf("X[%lu] = %u\n", i, cpu.registers[i]);
  }

  return 0;
}
