#include "utility/utility.hpp"
#include <chrono>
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
#include <stdalign.h>
#include <unordered_map>
#include <vector>

static constexpr auto n_instruction_bytes = sizeof(Instruction);

static constexpr auto ram_size = 0x400000;
alignas(64) auto memory = std::array<uint8_t, ram_size>{0};

// --- Debug stuff ---
size_t running_block_id = 0;

// --- Private function declarations ---

auto print_registers(CPU const &cpu) -> void;
auto print_block_info(InstructionBlock &block) -> void;

// --- main ---

int main(int argc, char **argv) {

  if (argc != 2) {
    std::printf("Usage: toy-v <elf_file>\n");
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

  size_t jit_index = 0;
  auto cpu = CPU(entry, memory.data(), memory.size());
  auto current_jit = JIT(jit_index);
  auto instruction_block_vector = std::vector<InstructionBlock>{};
  auto pc_func_map = std::unordered_map<uint64_t, LightBlock>{};

  size_t n_instructions = 0;

  auto const start = std::chrono::steady_clock::now();

  double comptime = 0.0f;
  while (cpu.pc <= memory.size() - n_instruction_bytes) {

    // Fetch instruction
    Instruction instruction = 0;
    std::memcpy(&instruction, memory.data() + cpu.pc, sizeof(Instruction));
    if (instruction == mret) {
      std::printf("MRET\n");
      break;
    }

#ifndef INTERPRETED
#ifndef NO_BT_MAP
    if (pc_func_map.contains(cpu.pc)) {
      // If instruction block function is found in map, call it, set the
      // PC to the next PC after the block, and continue
      auto const light_block = pc_func_map[cpu.pc];
      light_block.f(cpu.pc);
      cpu.pc = light_block.next_pc;
      n_instructions += light_block.n_instructions;
      continue;
    }
#endif

    auto block_found = false;
    for (auto &&block : instruction_block_vector) {
      // Check the instruction block vector
      if (block.contains(cpu.pc)) {
#ifndef NO_BT_MAP
        // This PC was used as a branch target, good chance it is used
        // again so add it to a map
        pc_func_map[cpu.pc] = {.n_instructions = block.n_instructions,
                               .next_pc = block.next_pc,
                               .f = block.f};
#endif
        block.f(cpu.pc);
        cpu.pc = block.next_pc;
        n_instructions += block.n_instructions;
        for (auto &&str : block.asm_strings) {
          CPRINT("%s\n", str.c_str());
        }
        block_found = true;
        break;
      }
    }
    if (block_found) {
      continue;
    }
#endif

    // No block found? Decode
    n_instructions++;
    decode(cpu, instruction, current_jit);

#ifndef INTERPRETED
    if (current_jit.done) {
      CPRINT("Create block: %lu - %lu, ID %lu\n", current_jit.first_pc,
             current_jit.last_pc, running_block_id);
      auto cstart = std::chrono::steady_clock::now();
      instruction_block_vector.push_back(
          {.id = running_block_id,
           .first_pc = current_jit.first_pc,
           .last_pc = current_jit.last_pc,
           .next_pc = current_jit.next_pc,
           .n_instructions = current_jit.n_instructions,
           .f = current_jit.compile(),
           .asm_strings = current_jit.asm_strings});
      auto cstop = std::chrono::steady_clock::now();
      comptime += std::chrono::duration<double>{cstop - cstart}.count();

      // Create new JIT context
      current_jit = JIT(++jit_index);

      running_block_id++;
    }
#endif
  }

  auto const stop = std::chrono::steady_clock::now();
  const std::chrono::duration<double> elapsed{stop - start};
  auto const elapsed_f = elapsed.count();

  print_registers(cpu);

  std::printf("Executed %lu instructions in %.4f s (%.4f Million)\n",
              n_instructions, elapsed_f,
              static_cast<double>(n_instructions) / 1000000);
  std::printf("Compiled %lu blocks\n", running_block_id);
  std::printf("Compilation time: %.4f s\n", comptime);
  std::printf("Simulation time: %.4f s\n", elapsed_f - comptime);

  auto const mips_raw =
      (static_cast<double>(n_instructions) / 1000000.0f) / elapsed_f;

  auto const mips_sim = (static_cast<double>(n_instructions) / 1000000.0f) /
                        (elapsed_f - comptime);

  std::printf("%.4f MIPS\n", mips_raw);
  std::printf("%.4f SIM MIPS\n", mips_sim);

  return 0;
}

auto print_registers(CPU const &cpu) -> void {
  for (size_t i = 0; i < cpu.registers.size(); ++i) {
    std::printf("X[%lu] = %u\n", i, cpu.registers[i]);
  }
}

auto print_block_info(InstructionBlock &block) -> void {
  CPRINT("Block ID: %lu\nPC Range: %08lx - %08lx\nNext PC:%08lx\n# "
         "Instructions: %lu\n",
         block.id, block.first_pc, block.last_pc, block.next_pc,
         block.n_instructions);
}