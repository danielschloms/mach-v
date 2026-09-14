/**
 * @file
 * @author Daniel Schloms
 * @brief This file provides the simulator program entry.
 */

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <decoder/decoder.hpp>
#include <architecture/riscv.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <jit/jit.hpp>
#include <stdalign.h>
#include <unordered_map>
#include <utility/utility.hpp>
#include <vector>

static constexpr auto yes_no(bool condition) -> char const * {
  return condition ? "Yes" : "No";
}

static constexpr auto n_instruction_bytes = sizeof(Instruction);

static constexpr auto ram_size = 0x400000;

static constexpr auto success_address = static_cast<reg_t>(-1);
static constexpr auto fail_address = static_cast<reg_t>(-2);

alignas(64) auto memory = std::array<uint8_t, ram_size>{0};

struct PrevBlockInfo {
  bool active_prev_block = false;
  size_t prev_block_id = 0;
};

// --- Private globals ---
double comptime = 0.0f;
size_t running_block_id = 0;
size_t jit_index = 0;
auto n_block_executions = std::vector<size_t>{0};
auto instruction_block_vector = std::vector<InstructionBlock>{};
auto pc_target_map = std::unordered_map<reg_t, size_t>{};

// --- Private function declarations ---

auto print_registers(CPU const &cpu) -> void;

auto print_registers_slice(CPU const &cpu, size_t const min,
                           size_t const max) -> void;

auto print_block_info(InstructionBlock const &block) -> void;

auto compile_jit(JIT &jit, bool direct_chain, size_t chain_id) -> void;

auto init() -> void {}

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
  auto jit_parent = JITParent(cpu);
  auto current_jit = JIT(jit_index, &jit_parent);
  auto const start = std::chrono::steady_clock::now();

  [[maybe_unused]] auto prev_block_info = PrevBlockInfo{};

  while (cpu.pc <= memory.size() - n_instruction_bytes) {

    // Fetch instructions
    auto const instruction = cpu.fetch(cpu.pc);

    if (instruction == mret) {
      std::printf("MRET\n");
      break;
    }

#ifndef INTERPRETED
    auto cur_block = InstructionBlock{};
    auto block_found = false;

    if (pc_target_map.contains(cpu.pc)) {
      cur_block = instruction_block_vector[pc_target_map[cpu.pc]];
      block_found = true;
    } else {
      for (auto &&b : instruction_block_vector) {
        if (b.contains(cpu.pc)) {
          // We had to search for this block, so put it in a map
          pc_target_map[cpu.pc] = b.id;
          block_found = true;
          cur_block = b;
          break;
        }
      }
    }

    if (block_found) {
      // If a block is currently being built, finish it and directly chain it
      // to this block
      if (current_jit.initialized) {
        compile_jit(current_jit, true, cur_block.id);
      }

      // Safe, because if we are here, at least one block exists, and the ID
      // is 0 in the default case (no previous block)
      auto &prev_block =
          instruction_block_vector[prev_block_info.prev_block_id];

      if (prev_block_info.active_prev_block) {

        if (prev_block.chain_info.end_branch) {
          // Previous block is valid and ends in branch
          if (cpu.pc == instruction_block_vector[prev_block_info.prev_block_id]
                            .chain_info.jump_target_pc) {
            // Branch was taken, so chain this block as the branch
            // target to the previous block
            prev_block.chain_info.branch_chain_id = cur_block.id;
            prev_block.chain_info.has_branch_chain = true;
          } else {
            // Branch not taken
            prev_block.chain_info.chain_id = cur_block.id;
            prev_block.chain_info.has_chain = true;
          }

        } else if (prev_block.chain_info.end_pc_rel_jump) {
          // Previous block is valid and ends in PC-relative jump
          prev_block.chain_info.chain_id = cur_block.id;
          prev_block.chain_info.has_chain = true;
        }
      }

      bool end_of_chain = false;
      do {
        cur_block.f(cpu.pc);
        n_block_executions[cur_block.id]++;
        if (cur_block.chain_info.has_branch_chain &&
            cpu.pc == cur_block.chain_info.jump_target_pc) {
          // There is a valid branch chain and the PC matches the branch
          // target
          cur_block =
              instruction_block_vector[cur_block.chain_info.branch_chain_id];
        } else if (cur_block.chain_info.has_chain &&
                   (!cur_block.chain_info.end_branch ||
                    cpu.pc != cur_block.chain_info.jump_target_pc)) {
          // There is a valid chain for successive instructions if it's not a
          // branch instruction, or if the target of a branch instruction is not
          // the jump target
          cur_block = instruction_block_vector[cur_block.chain_info.chain_id];
        } else {
          end_of_chain = true;
        }
      } while (!end_of_chain);

      prev_block_info.active_prev_block = true;
      prev_block_info.prev_block_id = cur_block.id;
      continue;
    }
#endif

    // No block found? Decode
    prev_block_info.active_prev_block = false;
    prev_block_info.prev_block_id = 0;
    cpu.instruction_count++;
    decode(cpu, instruction, current_jit);
    cpu.registers[zero] = 0;
#ifdef PRINT_ASM
    cpu.print_trace();
#endif

#ifndef INTERPRETED
    if (current_jit.done) {
      compile_jit(current_jit, false, 0);
    }
#endif
  }

  auto const stop = std::chrono::steady_clock::now();
  auto const elapsed = std::chrono::duration<double>{stop - start};
  auto const elapsed_f = elapsed.count();

  if (cpu.pc == success_address) {
    std::printf("Test success\n");
  } else if (cpu.pc == fail_address) {
    std::printf("Test fail\n");
  } else {
    std::printf("Illegal instruction address %lx\n",
                static_cast<uint64_t>(cpu.pc));
  }

  print_registers(cpu);

  std::printf("Executed %lu instructions in %.4f s (%.4f Million)\n",
              cpu.instruction_count, elapsed_f,
              static_cast<double>(cpu.instruction_count) / 1'000'000);
  std::printf("Compiled %lu blocks\n", running_block_id);
  std::printf("Compilation time: %.4f s\n", comptime);
  std::printf("Simulation time: %.4f s\n", elapsed_f - comptime);

  std::printf("Compiled block executions:\n");
  size_t total_block_executions = 0;
  double cuml_ct = 0.0;
  for (size_t i = 0; i < n_block_executions.size(); ++i) {
    if (n_block_executions[i] == 0) {
      continue;
    }
    auto const block = instruction_block_vector[i];
    auto const n_i = block.n_instructions;
    auto const n_e = n_block_executions[i];
    cuml_ct += block.comptime;
    std::printf("> ID %lu: %.4f CT, %lux, %lu instructions per block, 0x%08lx "
                "- 0x%08lx\n",
                i, block.comptime, n_e, n_i,
                static_cast<uint64_t>(block.first_pc),
                static_cast<uint64_t>(block.last_pc));
    total_block_executions += n_block_executions[i];
  }
  std::printf("Total compiled blocks executed: %lu\n", total_block_executions);
  std::printf("Executed blocks took %.4f s out of %.4f s of total block "
              "compilation time (%.2f %%)\n",
              cuml_ct, comptime, (cuml_ct / comptime) * 100.0);

  auto const mips_raw =
      (static_cast<double>(cpu.instruction_count) / 1'000'000.0f) / elapsed_f;

  auto const mips_sim =
      (static_cast<double>(cpu.instruction_count) / 1'000'000.0f) /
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
  std::printf("-----\nBlock ID: %lu\nPC Range: %08lx - %08lx\n# "
              "Instructions: %lu\nCan branch? %s\nBranch target PC: 0x%lx\nHas "
              "chain? %s, ID %lu\nHas branch chain? %s, ID %lu\n-----\n",
              block.id, static_cast<uint64_t>(block.first_pc),
              static_cast<uint64_t>(block.last_pc), block.n_instructions,
              yes_no(block.chain_info.end_branch),
              static_cast<uint64_t>(block.chain_info.jump_target_pc),
              yes_no(block.chain_info.has_chain), block.chain_info.chain_id,
              yes_no(block.chain_info.has_branch_chain),
              block.chain_info.branch_chain_id);
}

auto compile_jit(JIT &jit, bool direct_chain, size_t chain_id) -> void {
  if (!jit.initialized) {
    return;
  }
  auto const chain_info = ChainInfo{.end_branch = jit.end_branch,
                                    .end_pc_rel_jump = jit.end_pc_rel_jump,
                                    .has_chain = direct_chain,
                                    .has_branch_chain = false,
                                    .jump_target_pc = jit.jump_target_pc,
                                    .chain_id = chain_id,
                                    .branch_chain_id = 0};
  auto const cstart = std::chrono::steady_clock::now();
  InstructionBlock block = {.first_pc = jit.first_pc,
                            .last_pc = jit.last_pc,
                            .id = running_block_id,
                            .n_instructions = jit.n_instructions,
                            .chain_info = chain_info,
                            .f = jit.compile()};
  auto const cstop = std::chrono::steady_clock::now();
  auto const bcomptime = std::chrono::duration<double>{cstop - cstart}.count();
  block.comptime = bcomptime;
  comptime += bcomptime;

  // Create new JIT context
  jit = JIT(++jit_index, jit.parent);
  running_block_id++;

  // Debug/statistics
  n_block_executions.push_back(0);

  instruction_block_vector.push_back(block);
}