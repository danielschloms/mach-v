#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <decoder/decoder.hpp>
#include <decoder/riscv.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <jit/c_gccjit.hpp>
#include <jit/jit.hpp>
#include <stdalign.h>
#include <unordered_map>
#include <utility/utility.hpp>
#include <vector>

static constexpr auto n_instruction_bytes = sizeof(Instruction);

static constexpr auto ram_size = 0x400000;
alignas(64) auto memory = std::array<uint8_t, ram_size>{0};

// --- Private globals ---
double comptime = 0.0f;
size_t running_block_id = 0;
size_t jit_index = 0;
auto n_block_executions = std::vector<size_t>{0};
auto instruction_block_vector = std::vector<InstructionBlock>{};
auto jit_parent = JITParent();

// --- Private function declarations ---

auto print_registers(CPU const &cpu) -> void;
auto print_registers_slice(CPU const &cpu, size_t const min,
                           size_t const max) -> void;
auto print_block_info(InstructionBlock const &block) -> void;
inline auto compile_jit(C_GCCJIT &jit, InstructionBlock *const chain,
                        uint64_t const next_pc) -> void;

// --- main ---

int main(int argc, char **argv) {
  if (argc != 2) {
    std::printf("Usage: toy-v <elf_file>\n");
    return 1;
  }

  auto elf_path = std::filesystem::path(argv[1]);
  auto const entry = load_elf(elf_path, memory.data(), memory.size());
  if (entry == static_cast<uint64_t>(-1)) {
    std::printf("Womp Womp\n");
    return 1;
  }

  std::printf("Entry: 0x%08lx\n", entry);
  static constexpr Instruction mret = 0x30200073;

  auto cpu = CPU(entry, memory.data(), memory.size());
  auto pc_func_map = std::unordered_map<uint64_t, LightBlock>{};
  auto current_jit = C_GCCJIT(jit_index, &jit_parent);
  auto const start = std::chrono::steady_clock::now();

  while (cpu.pc <= memory.size() - n_instruction_bytes) {

    // Fetch instructions
    Instruction instruction = 0;
    std::memcpy(&instruction, memory.data() + cpu.pc, sizeof(Instruction));

    if (instruction == mret) {
      std::printf("MRET\n");
      break;
    }

#ifndef INTERPRETED
    auto block_found = false;
    for (auto &&block : instruction_block_vector) {
      // Check the instruction block vector
      if (block.contains(cpu.pc)) {
        // If a block is currently being built, finish it and directly chain it
        // to this block
        if (current_jit.initialized) {
          compile_jit(current_jit, &block, cpu.pc);
        }

        auto *cur_block = &block;
        while (cur_block) {

          cur_block->f(cpu.pc);
          cpu.pc = cur_block->next_pc;

          // Debug/statistics
          n_block_executions[cur_block->id]++;

          // Next block
          cur_block = cur_block->chain;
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
    cpu.instruction_count++;
    decode(cpu, instruction, current_jit);
#ifdef PRINT_ASM
    cpu.print_trace();
#endif
    cpu.registers[zero] = 0;

#ifndef INTERPRETED
    if (current_jit.done) {
      compile_jit(current_jit, nullptr, current_jit.next_pc);
    }
#endif
  }

  auto const stop = std::chrono::steady_clock::now();
  const std::chrono::duration<double> elapsed{stop - start};
  auto const elapsed_f = elapsed.count();

  print_registers(cpu);

  std::printf("Executed %lu instructions in %.4f s (%.4f Million)\n",
              cpu.instruction_count, elapsed_f,
              static_cast<double>(cpu.instruction_count) / 1000000);
  std::printf("Compiled %lu blocks\n", running_block_id);
  std::printf("Compilation time: %.4f s\n", comptime);
  std::printf("Simulation time: %.4f s\n", elapsed_f - comptime);

  std::printf("Compiled block executions:\n");
  size_t total_block_executions = 0;
  for (size_t i = 0; i < n_block_executions.size(); ++i) {
    if (n_block_executions[i] == 0) {
      continue;
    }
    auto const block = instruction_block_vector[i];
    auto const n_i = block.n_instructions;
    auto const n_e = n_block_executions[i];
    std::printf("\tID %lu: %lu (%lu instructions per block, %lu total)\n", i,
                n_e, n_i, n_i * n_e);
    total_block_executions += n_block_executions[i];
    for (auto &&instr : block.asm_strings) {
      std::printf("\t%s", instr.c_str());
    }
    std::printf("\tNext: %lx\n", block.next_pc);
  }
  std::printf("Total compiled blocks executed: %lu\n", total_block_executions);

  auto const mips_raw =
      (static_cast<double>(cpu.instruction_count) / 1000000.0f) / elapsed_f;

  auto const mips_sim =
      (static_cast<double>(cpu.instruction_count) / 1000000.0f) /
      (elapsed_f - comptime);

  std::printf("%.4f MIPS\n", mips_raw);
  std::printf("%.4f SIM MIPS\n", mips_sim);

  return 0;
}

// --- Private function definitions

auto print_registers(CPU const &cpu) -> void {
  for (size_t i = 0; i < cpu.registers.size(); ++i) {
    std::printf("X[%lu] (%s) = { 0x%x | %u | %i }\n", i, abi_name_table[i],
                cpu.registers[i], cpu.registers[i],
                static_cast<int32_t>(cpu.registers[i]));
  }
}

auto print_registers_slice(CPU const &cpu, size_t const min,
                           size_t const max) -> void {
  for (size_t i = min; i <= std::min(cpu.registers.size() - 1, max); ++i) {
    std::printf("    X[%lu] (%s) = { 0x%x | %u | %i }\n", i, abi_name_table[i],
                cpu.registers[i], cpu.registers[i],
                static_cast<int32_t>(cpu.registers[i]));
  }
}

auto print_block_info(InstructionBlock const &block) -> void {
  std::printf("Block ID: %lu\nPC Range: %08lx - %08lx\nNext PC:%08lx\n# "
              "Instructions: %lu\n",
              block.id, block.first_pc, block.last_pc, block.next_pc,
              block.n_instructions);
}

inline auto compile_jit(C_GCCJIT &jit, InstructionBlock *chain,
                        uint64_t next_pc) -> void {
  auto cstart = std::chrono::steady_clock::now();
  InstructionBlock block = {.id = running_block_id,
                            .first_pc = jit.first_pc,
                            .last_pc = jit.last_pc,
                            .next_pc = next_pc,
                            .n_instructions = jit.n_instructions,
                            .f = jit.compile(),
                            .asm_strings = jit.asm_strings,
                            .chain = chain};
  auto cstop = std::chrono::steady_clock::now();
  comptime += std::chrono::duration<double>{cstop - cstart}.count();

  // Create new JIT context
  jit = C_GCCJIT(++jit_index, &jit_parent);
  running_block_id++;

  // Debug/statistics
  n_block_executions.push_back(0);

  instruction_block_vector.push_back(block);
}