/**
 * @file
 * @author Daniel Schloms
 * @brief This file provides the simulator program entry.
 */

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
#include <memory>
#include <mmu/mmu.hpp>
#include <periphery/clint/clint.hpp>
#include <periphery/serial/keyboard.hpp>
#include <periphery/serial/tohost.hpp>
#include <periphery/video/simplevideo.hpp>
#include <stdalign.h>
#include <utility/utility.hpp>
#include <vector>

static_assert(std::endian::native == std::endian::little,
              "Only little endian machines are supported");

// --- Private constants ---

// For interpreted execution, after how many instructions is CLINT updated and
// checked?
// constexpr auto interrupt_interval = 20;

// --- Private globals ---

double comptime = 0.0f;
size_t jit_index = 0;
auto n_block_executions = std::vector<size_t>{0};
auto instruction_block_vector = std::vector<InstructionBlock>{};
auto prev_block_info = PrevBlockInfo{};
// JITs of blocks that have been built but not yet compiled. Indexed by block
// id. A block is compiled lazily, the first time it is re-entered, so cold
// blocks (which are never re-entered) are never compiled at all.
auto pending_jits = std::vector<std::unique_ptr<JIT>>{};

// --- Private function declarations ---

auto print_registers(CPU const &cpu) -> void;

auto handle_interrupts(CPU &cpu) -> void;

auto execute(CPU &cpu, JITParent const &jit_parent) -> void;

// DBT-only functions
#ifndef INTERPRETED
auto finish_block(JIT &jit, bool const direct_chain, size_t const chain_id)
    -> void;

auto walk_block_chain(CPU &cpu, size_t block_id) -> size_t;

auto compile_pending_block(size_t const block_id, CPU &cpu) -> void;
#endif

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
  // auto cpus = std::to_array({&cpu});

  // auto clint = Clint(0x90000000, "clint", cpus);
  // MMU::register_device(&clint);
  // auto tohost = ToHostExit(0x80000000, "tohost");
  // MMU::register_device(&tohost);
  // auto video = SimpleVideo<640, 400>(0x80001000, "video");
  // MMU::register_device(&video);
  // auto keyboard = Keyboard(0x80002000, "keyboard");
  // MMU::register_device(&keyboard);

  auto jit_parent = JITParent(cpu);
  auto const stop_setup = std::chrono::steady_clock::now();
  auto const elapsed_setup =
      std::chrono::duration<double>{stop_setup - start_setup}.count();
  std::printf("[Main] Setup time: %.4f s\n", elapsed_setup);
  std::printf("[Main] Starting "
              "execution\n");
  std::printf("----------------------------------------\n");

  // Main execution loop
  auto const start_exec = std::chrono::steady_clock::now();
  execute(cpu, jit_parent);
  auto const stop_exec = std::chrono::steady_clock::now();

  auto const elapsed_exec =
      std::chrono::duration<double>{stop_exec - start_exec}.count();

  std::printf("----------------------------------------\n");
  std::printf("[Main] Done\n");
  std::printf("[Main] Executed %lu instructions in %.4f s (%.4f Million)\n",
              cpu.instruction_count, elapsed_exec,
              static_cast<double>(cpu.instruction_count) / 1'000'000);

#ifndef INTERPRETED
  std::printf("[Main] Created %lu blocks\n", jit_index);
  std::printf("[Main] Compilation time: %.4f s\n", comptime);
  std::printf("[Main] Simulation time: %.4f s\n", elapsed_exec - comptime);
  size_t total_block_executions = 0;
  double cuml_ct = 0.0;
  for (size_t i = 0; i < n_block_executions.size(); ++i) {
    if (n_block_executions[i] == 0) {
      continue;
    }
    auto const block = instruction_block_vector[i];
    cuml_ct += block.comptime;
    total_block_executions += n_block_executions[i];
  }
  std::printf("[Main] Total compiled blocks executed: %lu\n",
              total_block_executions);
  std::printf("[Main] Executed blocks took %.4f s out of %.4f s of total block "
              "compilation time (%.2f %%)\n",
              cuml_ct, comptime, (cuml_ct / comptime) * 100.0);
  size_t n_executed_blocks = 0;
  for (auto const count : n_block_executions) {
    if (count > 0) {
      ++n_executed_blocks;
    }
  }
  std::printf("[Main] Executed blocks: %lu of %lu\n", n_executed_blocks,
              instruction_block_vector.size());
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

auto execute(CPU &cpu, JITParent const &jit_parent) -> void {
  auto current_jit = JIT(jit_index, &jit_parent);

  while (!cpu.exit) {

    // Fetch instructions
    Instruction instruction = 0;
    if (!MMU::fetch(cpu.pc, instruction)) {
      // TODO: should trap
      std::printf("[Main] Error, instruction access fault\n");
      break;
    }

#ifndef INTERPRETED
    if (cpu.pc_target_map.contains(cpu.pc)) {
      auto const cur_block_id = cpu.pc_target_map[cpu.pc];
      // Compile the block lazily, the first time it is re-entered.
      if (!instruction_block_vector[cur_block_id].is_compiled) {
        compile_pending_block(cur_block_id, cpu);
      }
      // If a block is currently being built, finish it and directly chain it
      // to this block
      if (current_jit.initialized) {
        finish_block(current_jit, true, cur_block_id);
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
            prev_block.chain_info.branch_chain_id = cur_block_id;
            prev_block.chain_info.has_branch_chain = true;
          } else {
            // Branch not taken
            prev_block.chain_info.chain_id = cur_block_id;
            prev_block.chain_info.has_chain = true;
          }

        } else if (prev_block.chain_info.end_pc_rel_jump) {
          // Previous block is valid and ends in PC-relative jump
          prev_block.chain_info.chain_id = cur_block_id;
          prev_block.chain_info.has_chain = true;
        }
      }

      // Walk the block chain; returns the id of the last block executed.
      prev_block_info.prev_block_id = walk_block_chain(cpu, cur_block_id);
      prev_block_info.active_prev_block = true;
      continue;
    }
#endif

    // No block found? Decode
#ifndef INTERPRETED
    prev_block_info.active_prev_block = false;
    prev_block_info.prev_block_id = 0;
#endif
    cpu.instruction_count++;
    decode(cpu, current_jit, instruction);

#ifdef INTERRUPTS
    if (!(cpu.instruction_count % interrupt_interval)) {
      // TODO: very expensive
      clint.update();
      handle_interrupts(cpu);
    }
#endif

#ifndef INTERPRETED
    if (current_jit.done && current_jit.initialized) {
      finish_block(current_jit, false, 0);
    }
#endif
  }
}

// DBT-only functions
#ifndef INTERPRETED
auto finish_block(JIT &jit, bool const direct_chain, size_t const chain_id)
    -> void {
  // The block is finished, but compilation is deferred. Store the JIT so it can
  // be compiled lazily when the block is first re-entered.
  auto const id = jit.index;
  auto *const parent = jit.parent;
  if (pending_jits.size() <= id) {
    pending_jits.resize(id + 1);
  }
  pending_jits[id] = std::make_unique<JIT>(std::move(jit));
  pending_jits[id]->pending_has_chain = direct_chain;
  pending_jits[id]->pending_chain_id = chain_id;

  // Create a placeholder block (marked not-yet-compiled). The real block is
  // filled in by compile_pending_block when it is first dispatched to.
  n_block_executions.push_back(0);
  instruction_block_vector.push_back(InstructionBlock{
      .is_compiled = false, .id = id, .f = nullptr, .jit_result = nullptr});

  // Create a new JIT context for the next block.
  jit = JIT(++jit_index, parent);
}

auto compile_pending_block(size_t const block_id, CPU &cpu) -> void {
  auto &block = instruction_block_vector[block_id];
  auto const jump_rel =
      block.chain_info.end_branch || block.chain_info.end_pc_rel_jump;
  // Is a relative jump, to a valid PC, that is inside this block
  // => jump to self
  auto const jump_self =
      jump_rel && cpu.pc_target_map.contains(block.chain_info.jump_target_pc) &&
      (cpu.pc_target_map[block.chain_info.jump_target_pc] == block_id);

  auto &cached_jit = *pending_jits[block_id];
  block = cached_jit.compile(jump_self);
  comptime += block.comptime;
  pending_jits[block_id].reset();
}

auto walk_block_chain(CPU &cpu, size_t block_id) -> size_t {
  size_t id = block_id;
  while (true) {
    auto &cur = instruction_block_vector[id];
    // Compile if block is not already compiled
    if (!cur.is_compiled) {
      compile_pending_block(id, cpu);
    }
    cur.f(cpu.pc);
    n_block_executions[id]++;
    auto const pc = cpu.pc;
    auto const &chain_info = cur.chain_info;
    if (chain_info.has_branch_chain && pc == chain_info.jump_target_pc) {
      // There is a valid branch chain and the PC matches the branch target
      id = chain_info.branch_chain_id;
    } else if (chain_info.has_chain &&
               (!chain_info.end_branch || pc != chain_info.jump_target_pc)) {
      // There is a valid chain for successive instructions if it's not a
      // branch instruction, or if the target of a branch instruction is not
      // the jump target
      id = chain_info.chain_id;
    } else {
      break;
    }
  }
  return id;
}
#endif