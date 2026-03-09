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
#include <cstdint>
#include <decoder/decoder.hpp>
#include <decoder/instructions.hpp>
#include <elfio/elfio.hpp>
#include <elfio/elfio_dump.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <iostream>
#include <math.h>
#include <print>
#include <vector>

using namespace ELFIO;
using Instruction = uint32_t;
static constexpr auto n_instruction_bytes = sizeof(Instruction);

constexpr auto ram_size = 0x40000;
auto memory = std::array<uint8_t, ram_size>{0};

void test_instruction_block_idea() {
  using InstructionBlock =
      std::vector<void (*)(RegisterFile &, uint32_t, uint32_t, uint32_t)>;
  auto instr_block = InstructionBlock{0};
  instr_block.reserve(500);
}

int main(int argc, char **argv) {
  if (argc != 2) {
    std::cout << "Usage: tutorial <elf_file>" << std::endl;
    return 1;
  }

  auto elf_path = std::filesystem::path(argv[1]);
  auto pc = load_elf(elf_path, memory.data(), memory.size());
  if (pc == -1) {
    std::println("Womp Womp");
    return 1;
  }

  std::println("Entry: {:0>8x}", pc);
  auto run = true;
  while (pc <= memory.size() - n_instruction_bytes) {
    // Fetch instruction
    Instruction instruction = 0;
    std::memcpy(&instruction, memory.data() + pc, n_instruction_bytes);
    if (instruction == 0x30200073) {
      std::println("MRET");
      break;
    }
    decode(instruction);
    pc += n_instruction_bytes;
  }

  return 0;
}
