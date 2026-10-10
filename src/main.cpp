/**
 * @file
 * @author Daniel Schloms
 * @brief This file provides the simulator program entry.
 */

#include <algorithm>
#include <architecture/riscv.hpp>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <decoder/decoder.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <jit/jit.hpp>
#include <mmu/mmu.hpp>
#include <periphery/clint/clint.hpp>
#include <periphery/uart/tohost.hpp>
#include <periphery/video/simplevideo.hpp>
#include <stdalign.h>
#include <utility/utility.hpp>
#include <vector>

static_assert(std::endian::native == std::endian::little,
              "Only little endian machines are supported");

static constexpr auto yes_no(bool condition) -> char const * {
  return condition ? "Yes" : "No";
}

struct PrevBlockInfo {
  bool active_prev_block = false;
  size_t prev_block_id = 0;
};

// --- Private globals ---
double comptime = 0.0f;
size_t jit_index = 0;
auto n_block_executions = std::vector<size_t>{0};
auto instruction_block_vector = std::vector<InstructionBlock>{};
auto prev_block_info = PrevBlockInfo{};

// --- Private function declarations ---

auto print_registers(CPU const &cpu) -> void;

auto print_registers_slice(CPU const &cpu, size_t const min, size_t const max)
    -> void;

auto print_block_info(InstructionBlock const &block) -> void;

auto compile_jit(JIT &jit, bool direct_chain, size_t chain_id) -> void;

auto handle_interrupts(CPU &cpu) -> void;

#define MEASURE(desc, code)                                                    \
  auto const start_##desc = std::chrono::steady_clock::now();                  \
  code auto const stop_##desc = std::chrono::steady_clock::now();              \
  auto const elapsed_##desc =                                                  \
      std::chrono::duration<double>{stop_##desc - start_##desc};               \
  std::printf("%s took %.4f s\n", #desc, elapsed_##desc.count());

// --- main ---

int main(int argc, char **argv) {
  if (argc != 2) {
    std::printf("Usage: toy-v <elf_file>\n");
    return -1;
  }

  MMU::init();

  auto const start_load = std::chrono::steady_clock::now();
  auto const elf_path = std::filesystem::path(argv[1]);
  auto const entry_opt = load_elf(elf_path);
  auto const stop_load = std::chrono::steady_clock::now();
  if (!entry_opt) {
    return -1;
  }
  auto const entry = entry_opt.value();
  auto const elapsed_load =
      std::chrono::duration<double>{stop_load - start_load}.count();
  std::printf("[Main] ELF load time: %.4f s\n", elapsed_load);

  auto const start_setup = std::chrono::steady_clock::now();
  auto cpu = CPU(entry);
  auto cpus = std::to_array({&cpu});

  auto clint = Clint(0x90000000, "clint", cpus);
  MMU::register_device(&clint);
  auto tohost = ToHostExit(0x80000000, "tohost");
  MMU::register_device(&tohost);
  // auto video = SimpleVideo<64, 32>(0x80001000, "video");
  // MMU::register_device(&video);

  auto jit_parent = JITParent(cpu);
  auto current_jit = JIT(jit_index, &jit_parent);
  auto const stop_setup = std::chrono::steady_clock::now();
  auto const elapsed_setup =
      std::chrono::duration<double>{stop_setup - start_setup}.count();
  std::printf("[Main] Setup time: %.4f s\n", elapsed_setup);
  std::printf("[Main] Starting "
              "execution\n");
  std::printf("----------------------------------------\n");

  auto const start_exec = std::chrono::steady_clock::now();
  while (!cpu.exit) {

    // Fetch instructions
    auto const instruction_opt = MMU::fetch(cpu.pc);
    if (!instruction_opt) {
      // TODO: should trap
      std::printf("[Main] Error, instruction access fault\n");
      break;
    }
    auto const instruction = instruction_opt.value();

#ifndef INTERPRETED
    if (cpu.pc_target_map.contains(cpu.pc)) {
      auto cur_block = instruction_block_vector[cpu.pc_target_map[cpu.pc]];
      // If a block is currently being built, finish it and directly chain it
      // to this block
      if (current_jit.initialized) {
        compile_jit(current_jit, true, cur_block.id);
      }

      // Chain block if we come here from another compiled block
      if (prev_block_info.active_prev_block) {
        // Safe, because if we are here, at least one block exists, and the ID
        // is 0 in the default case (no previous block)
        auto &prev_block =
            instruction_block_vector[prev_block_info.prev_block_id];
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

      // Walk the block chain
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
    decode(cpu, current_jit, instruction);
    cpu.registers[zero] = 0;
    clint.update();
    handle_interrupts(cpu);

#ifndef INTERPRETED
    if (current_jit.done) {
      compile_jit(current_jit, false, 0);
    }
#endif
  }

  auto const stop_exec = std::chrono::steady_clock::now();
  auto const elapsed_exec =
      std::chrono::duration<double>{stop_exec - start_exec}.count();

  // print_registers(cpu);

  std::printf("----------------------------------------\n");
  std::printf("[Main] Done\n");
  std::printf("[Main] Executed %lu instructions in %.4f s (%.4f Million)\n",
              cpu.instruction_count, elapsed_exec,
              static_cast<double>(cpu.instruction_count) / 1'000'000);

#ifndef INTERPRETED
  std::printf("[Main] Compiled %lu blocks\n", jit_index);
  std::printf("[Main] Compilation time: %.4f s\n", comptime);
  std::printf("[Main] Simulation time: %.4f s\n", elapsed_exec - comptime);
  size_t total_block_executions = 0;
  double cuml_ct = 0.0;
  for (size_t i = 0; i < n_block_executions.size(); ++i) {
    if (n_block_executions[i] == 0) {
      continue;
    }
    auto const block = instruction_block_vector[i];
    // auto const n_i = block.n_instructions;
    // auto const n_e = n_block_executions[i];
    cuml_ct += block.comptime;
    // std::printf("> ID %lu: %.4f CT, %lux, %lu instructions per block, 0x%08lx
    // "
    //             "- 0x%08lx\n",
    //             i, block.comptime, n_e, n_i,
    //             static_cast<uint64_t>(block.first_pc),
    //             static_cast<uint64_t>(block.last_pc));
    total_block_executions += n_block_executions[i];
  }
  std::printf("[Main] Total compiled blocks executed: %lu\n",
              total_block_executions);
  std::printf("[Main] Executed blocks took %.4f s out of %.4f s of total block "
              "compilation time (%.2f %%)\n",
              cuml_ct, comptime, (cuml_ct / comptime) * 100.0);
#endif

  auto const mips_raw =
      (static_cast<double>(cpu.instruction_count) / 1'000'000.0f) /
      elapsed_exec;

  auto const mips_sim =
      (static_cast<double>(cpu.instruction_count) / 1'000'000.0f) /
      (elapsed_exec - comptime);

  std::printf("[Main] %.4f MIPS\n", mips_raw);
  std::printf("[Main] %.4f SIM MIPS\n", mips_sim);

  return cpu.exit_code;
}

// --- Private function definitions

auto print_registers(CPU const &cpu) -> void {
  for (size_t i = 0; i < cpu.registers.size(); ++i) {
    std::printf("X[%lu] (%s) = { 0x%x | %u | %i }\n", i, abi_name_table[i],
                cpu.registers[i], cpu.registers[i],
                static_cast<int32_t>(cpu.registers[i]));
  }
}

auto print_registers_slice(CPU const &cpu, size_t const min, size_t const max)
    -> void {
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
  auto const block_comp_start = std::chrono::steady_clock::now();
  InstructionBlock block = {.first_pc = jit.first_pc,
                            .last_pc = jit.last_pc,
                            .id = jit.index,
                            .n_instructions = jit.n_instructions,
                            .chain_info = chain_info,
                            .f = jit.compile()};
  auto const block_comp_stop = std::chrono::steady_clock::now();
  auto const block_comptime =
      std::chrono::duration<double>{block_comp_stop - block_comp_start}.count();
  block.comptime = block_comptime;
  comptime += block_comptime;

  // Create new JIT context
  jit = JIT(++jit_index, jit.parent);

  // Debug/statistics
  n_block_executions.push_back(0);

  instruction_block_vector.push_back(block);
}

auto handle_interrupts(CPU &cpu) -> void {
  // Return if machine interrupts are disabled
  if (!((cpu.csrs[mstatus] >> mstatus_mie) & 1)) {
    return;
  }

  // Currently only timer interrupt is considered (mip.MTI)
  if (cpu.csrs[mip] & (1U << mti)) {
    // Set previous machine interrupt enable bit if machine interrupts are
    // enabled, i.e. set mstatus.MPIE bit if mstatus.MIE is set
    cpu.csrs[mstatus] &= clear_bit_mask(mstatus_mpie);
    auto const mie_bit = cpu.csrs[mstatus] & (1_reg << mstatus_mie);
    cpu.csrs[mstatus] |= mie_bit << (mstatus_mpie - mstatus_mie);
    // Disable global machine interrupt enable, i.e. clear mstatus.MIE
    cpu.csrs[mstatus] &= clear_bit_mask(mstatus_mie);
    cpu.csrs[mepc] = cpu.pc;
    cpu.csrs[mcause] = m_machine_timer_interrupt;
    cpu.write_pc_abs(cpu.csrs[mtvec]);
  }
}