/**
 * @file
 * @author Daniel Schloms
 * @brief Run loop of the DBT simulator (see dbt.hpp).
 */

#include "trace.hpp"
#include <algorithm>
#include <architecture/riscv.hpp>
#include <architecture/trap.hpp>
#include <chrono>
#include <cpu/cpu.hpp>
#include <cstdio>
#include <decoder/decoder.hpp>
#include <isa/block_translator.hpp>
#include <isa/decode.hpp>
#include <isa/fetch.hpp>
#include <isa/traits.hpp>
#include <jit/gccjit/background_compiler.hpp>
#include <jit/gccjit/batch.hpp>
#include <libgccjit.h>
#include <memory>
#include <print>
#include <runner/dbt.hpp>
#include <utility>

Dbt::Dbt(CPU &cpu, JitOptions const &options)
    : cpu_(cpu), parent_(cpu, *entry_table_, options.opt_level),
      compile_threshold_(options.compile_threshold) {
  if (!options.sync_compile) {
    background_compiler_ = std::make_unique<gccjit::BackgroundCompiler>();
  }
  std::println("[Main] JIT optimization level: O{}, compile threshold: {}, "
               "{} compilation",
               options.opt_level, compile_threshold_,
               options.sync_compile ? "synchronous" : "background");
}

auto Dbt::run() -> void {
  auto &cpu = cpu_;
  new_batch();
  auto current_jit =
      isa::BlockTranslator(blocks_.size(), &parent_, &cpu, batch_.context);
  auto disabled_jit = isa::BlockTranslator(isa::BlockTranslator::DisabledTag{});

  while (true) {
    run_known_blocks(current_jit, disabled_jit);
    // No block found: execute the instruction and record it
    step(current_jit);
    if (current_jit.done && current_jit.initialized) {
      finish_block(current_jit);
    }
  }
}

auto Dbt::run_known_blocks(isa::BlockTranslator &current_jit,
                           isa::BlockTranslator &disabled_jit) -> void {
  auto &cpu = cpu_;
  while (true) {
    auto const id = cpu.pc_target_map.find(cpu.pc);
    if (id == PcTargetMap::npos) {
      return;
    }
    // If a block is currently being built, finish it and directly chain it
    // to this block
    if (current_jit.initialized) {
      finish_block(current_jit);
    }
    auto const &block = blocks_[id];
    if (!block.is_compiled && background_compiler_ &&
        background_compiler_->has_results()) {
      install_compiled_blocks();
    }
    auto &record = records_[id];
    if (!block.is_compiled && !std::ranges::contains(record.entries, cpu.pc)) {
      record.entries.push_back(cpu.pc);
    }
    // Record a hot dropped block, or a compiled block that is often entered
    // where it has no entry, again from its start, so it is not split into
    // pieces. If it is not entered there, from where it is entered.
    if (record.state == BlockState::dropped_hot &&
        (cpu.pc == record.pcs.front() ||
         (block.is_compiled ? record.missed : record.interpreted) >=
             2 * compile_threshold_)) {
      rerecord_block(id);
      return;
    }
    if (!block.is_compiled) {
      // Compiles the block if it is hot and compilation is synchronous
      maybe_submit_batch(current_jit);
    }
    if (block.is_compiled) {
      run_compiled_block(id, disabled_jit);
    } else {
      interpret_block(id, disabled_jit);
    }
  }
}

auto Dbt::run_compiled_block(size_t const id,
                             isa::BlockTranslator &disabled_jit) -> void {
  auto &record = records_[id];
  auto const pc = cpu_.pc;
  auto const before = cpu_.instruction_count;
  // The program may end inside the block (request_exit())
  in_compiled_code_ = true;
  blocks_[id].f(pc);
  in_compiled_code_ = false;
  // A trapping instruction (ecall) does not count, but changes the PC
  if (cpu_.instruction_count != before || cpu_.pc != pc) {
    ++record.executions;
    return;
  }
  // The block function has no entry at pc (it was not entered there before it
  // was compiled), or it left before a load or store at pc, which accesses a
  // device or fails (GCCJIT::get_leave_exit()): interpret. If that happens
  // often, the block is recorded again, with pc as an entry.
  interpret_block(id, disabled_jit);
  if (!std::ranges::contains(record.entries, pc)) {
    record.entries.push_back(pc);
  }
  record.missed += cpu_.instruction_count - before;
  if (record.state == BlockState::submitted &&
      record.missed >= compile_threshold_) {
    record.state = BlockState::dropped_hot;
  }
}

auto Dbt::print_stats(double const elapsed) -> void {
  if (in_compiled_code_) {
    // Compiled code keeps its instruction count in a local. Passing it to
    // every store that may reach a device costs 1-2 % (register allocation).
    std::println(stderr,
                 "[Main] Warning, the program ended inside a compiled block: "
                 "what ran since the block was entered is not counted");
  }
  std::println("[Main] Created {} blocks", blocks_.size());
  std::println("[Main] Compilation time: {:.4f} s", compile_time_);
  auto const background_time =
      background_compiler_ ? background_compiler_->compile_time() : 0.0;
  if (background_compiler_) {
    std::println("[Main] Background compilation time: {:.4f} s",
                 background_time);
  }
  std::println("[Main] Simulation time: {:.4f} s", elapsed - compile_time_);

  size_t total_executions = 0;
  size_t n_executed = 0;
  double executed_time = 0.0;
  size_t interpreted = 0;
  size_t missed = 0;
  for (auto const &record : records_) {
    interpreted += record.interpreted;
    missed += record.missed;
  }
  // Recorded instructions are interpreted too, the rest ran compiled
  auto const share = [&](size_t const n) -> double {
    return 100.0 * static_cast<double>(n) /
           static_cast<double>(cpu_.instruction_count);
  };
  std::println("[Main] Interpreted instructions in known blocks: {} ({:.2f} "
               "%), of them without a compiled entry: {} ({:.2f} %)",
               interpreted, share(interpreted), missed, share(missed));
  for (size_t id = 0; id < records_.size(); ++id) {
    if (records_[id].executions == 0) {
      continue;
    }
    ++n_executed;
    total_executions += records_[id].executions;
    executed_time += blocks_[id].comptime;
  }
  auto const total_time = compile_time_ + background_time;
  std::println("[Main] Total compiled blocks executed: {}", total_executions);
  std::println("[Main] Executed blocks took {:.4f} s out of {:.4f} s of total "
               "block compilation time ({:.2f} %)",
               executed_time, total_time, (executed_time / total_time) * 100.0);
  std::println("[Main] Executed blocks: {} of {}", n_executed, blocks_.size());

  // Blocks whose background compilation finished after their last dispatch
  // have not been installed yet, but count as compiled
  if (background_compiler_) {
    install_compiled_blocks();
  }
  auto const n_compiled = std::ranges::count_if(
      blocks_, [](auto const &block) -> bool { return block.is_compiled; });
  std::println("[Main] Compiled blocks: {} of {}", n_compiled, blocks_.size());
}

auto Dbt::step(isa::BlockTranslator &jit) -> void {
  auto &cpu = cpu_;
  cpu.jit = &jit;
#ifndef PRINT_ASM
  // With PRINT_ASM, every instruction is decoded again below, which also starts
  // its trace line
  if (auto *const entry = cached_entry(cpu.pc); entry != nullptr) [[likely]] {
    cpu.instruction_count++;
    entry->handler(cpu, entry->insn);
    return;
  }
#endif
  isa::Insn instruction = 0;
  if (!isa::fetch(cpu.pc, instruction)) {
    // The trap handler does not belong to the recorded block
    jit.end_block();
    take_instruction_access_fault(cpu);
    return;
  }
  cpu.instruction_count++;
#ifdef PRINT_RW
  // A function called by compiled code may not have completed the instruction,
  // which is repeated here. A vector load or store continues after the elements
  // it has already accessed, so the memory accesses are kept.
  cpu.state.reads.clear();
  cpu.state.writes.clear();
#endif
#ifdef PRINT_ASM
  start_trace(cpu, instruction);
#endif
  isa::decode(instruction)(cpu, instruction);
#ifdef PRINT_ASM
  // Without the decode cache path, exactly one instruction was executed, both
  // when recording and when interpreting a known block
  print_trace(cpu);
#endif
}

auto Dbt::interpret_block(size_t const id, isa::BlockTranslator &disabled_jit)
    -> void {
  // Interpret with threaded dispatch, but stop once the block may become hot,
  // so the state change is not delayed
  auto &record = records_[id];
  auto const counting = record.state == BlockState::recorded ||
                        record.state == BlockState::dropped;
  auto const until_hot = counting && record.interpreted < compile_threshold_
                             ? compile_threshold_ - record.interpreted
                             : max_dispatch_budget;
  disabled_jit.dispatch_block = id;
  disabled_jit.dispatch_budget = std::min(until_hot, max_dispatch_budget) - 1;
  auto const before = cpu_.instruction_count;
  step(disabled_jit);
  disabled_jit.dispatch_budget = 0;
  record.interpreted += cpu_.instruction_count - before;
  if (counting && record.interpreted >= compile_threshold_) {
    if (record.state == BlockState::recorded) {
      record.state = BlockState::hot;
      ++batch_.n_hot;
    } else {
      record.state = BlockState::dropped_hot;
    }
  }
}

auto Dbt::finish_block(isa::BlockTranslator &jit) -> void {
  // The block is finished, but compilation is deferred until it is hot. It
  // stays in the current batch until the batch is compiled. Block ids are
  // assigned in order, so the block's id is the size of blocks_.
  auto const id = jit.index;
  blocks_.push_back(gccjit::InstructionBlock{
      .is_compiled = false,
      .id = id,
      .f = nullptr,
      .jit_result = nullptr,
  });
  auto record = BlockRecord{
      .state = next_block_hot_ ? BlockState::hot : BlockState::recorded,
      .pcs = {},
      .entries = std::exchange(next_block_entries_, {}),
  };
  if (next_block_hot_) {
    ++batch_.n_hot;
    next_block_hot_ = false;
  }
  for (auto const &info : jit.block_vector) {
    record.pcs.push_back(info.target_pc);
  }
  if (!std::ranges::contains(record.entries, record.pcs.front())) {
    record.entries.push_back(record.pcs.front());
  }
  records_.push_back(std::move(record));
  batch_.jits.push_back(std::make_unique<isa::BlockTranslator>(std::move(jit)));

  // The next block is recorded into the same batch
  jit = isa::BlockTranslator(id + 1, &parent_, &cpu_, batch_.context);
}

auto Dbt::new_batch() -> void {
  batch_ = Batch{
      .context = gcc_jit_context_new_child_context(parent_.context),
      .jits = {},
      .n_hot = 0,
  };
}

auto Dbt::maybe_submit_batch(isa::BlockTranslator &current_jit) -> void {
  if (batch_.n_hot == 0 ||
      (background_compiler_ && !background_compiler_->idle())) {
    return;
  }
  auto const start = std::chrono::steady_clock::now();

  // Hot blocks are compiled (and may call each other directly), the others
  // are dropped. All blocks have to be finalized, as the context must be valid
  auto targets = gccjit::BatchTargets{};
  for (auto const &jit : batch_.jits) {
    if (records_[jit->index].state == BlockState::hot) {
      for (auto const pc : records_[jit->index].entries) {
        if (cpu_.pc_target_map.find(pc) == jit->index) {
          targets.emplace(pc, jit->function);
        }
      }
    }
  }
  auto job = gccjit::CompileJob{.context = batch_.context, .blocks = {}};
  for (auto const &jit : batch_.jits) {
    jit->finalize(targets, records_[jit->index].entries, jit->refusals());
    auto &state = records_[jit->index].state;
    if (state == BlockState::hot) {
      jit->make_wrapper();
      job.blocks.push_back({.id = jit->index, .name = jit->name});
      state = BlockState::submitted;
    } else {
      state = BlockState::dropped;
    }
  }
  new_batch();
  current_jit.rebind(batch_.context);

  if (background_compiler_) {
    background_compiler_->submit(std::move(job));
    return;
  }
  for (auto const &block : gccjit::compile_job(job)) {
    install_block(block);
  }
  compile_time_ +=
      std::chrono::duration<double>{std::chrono::steady_clock::now() - start}
          .count();
}

auto Dbt::rerecord_block(size_t const id) -> void {
  for (auto const pc : records_[id].pcs) {
    if (cpu_.pc_target_map.find(pc) == id) {
      cpu_.pc_target_map.erase(pc);
    }
  }
  // Recorded again from the current PC, then compiled with the next batch.
  // The new block keeps the entries (those it contains).
  records_[id].state = BlockState::replaced;
  next_block_hot_ = true;
  next_block_entries_ = std::move(records_[id].entries);
}

auto Dbt::install_compiled_blocks() -> void {
  for (auto const &block : background_compiler_->take_results()) {
    install_block(block);
  }
}

auto Dbt::install_block(gccjit::InstructionBlock const &block) -> void {
  blocks_[block.id] = block;
  // Compiled code chains to the block's entries from now on
  for (auto const pc : records_[block.id].entries) {
    if (cpu_.pc_target_map.find(pc) == block.id) {
      entry_table_->set(pc, block.f);
    }
  }
}
