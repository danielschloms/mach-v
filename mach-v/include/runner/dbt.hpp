/**
 * @file
 * @author Daniel Schloms
 * @brief Run loop of the DBT simulator (mach-v).
 */

#pragma once

#ifndef INTERPRETED

#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <isa/block_translator.hpp>
#include <isa/traits.hpp>
#include <jit/gccjit/background_compiler.hpp>
#include <jit/gccjit/names.hpp>
#include <jit/gccjit/parent.hpp>
#include <libgccjit.h>
#include <memory>
#include <runner/options.hpp>
#include <vector>

/**
 * @brief Run loop of the DBT simulator: tiered execution of translation
 * blocks.
 *
 * New code is interpreted and recorded into translation blocks. Known blocks
 * are interpreted without recording until they are hot
 * (JitOptions::compile_threshold), then compiled and run natively.
 *
 * Blocks are recorded into a batch (one libgccjit context), compiled at once
 * when the background compiler is idle. Blocks of the batch that are not hot
 * are dropped and recorded again once they are.
 *
 * Same interface as Interpreter, so main() uses either one.
 */
class Dbt {
public:
  /// Call after all memory regions and devices are registered
  Dbt(CPU &cpu, JitOptions const &options);
  Dbt(Dbt const &) = delete;
  Dbt(Dbt &&) = delete;
  auto operator=(Dbt const &) -> Dbt & = delete;
  auto operator=(Dbt &&) -> Dbt & = delete;
  ~Dbt() = default;

  /// Executes instructions until the guest exits through
  /// machine::request_exit(). Does not return.
  [[noreturn]] auto run() -> void;

  /// Time spent compiling on the execution thread (synchronous compilation)
  [[nodiscard]] auto compile_time() const -> double { return compile_time_; }

  /// Prints the block and compilation statistics. elapsed: execution time
  auto print_stats(double elapsed) -> void;

private:
  enum class BlockState : uint8_t {
    recorded,    // in the current batch, not hot (yet)
    hot,         // in the current batch, compiled with it
    submitted,   // compiling or compiled
    dropped,     // not hot when its batch was compiled
    dropped_hot, // dropped, then hot, or compiled and often entered where it
                 // has no entry: recorded again when entered at its start
    replaced,    // dropped_hot, then recorded again as a new block
  };

  /// Bookkeeping of a block, indexed by block id like blocks_
  struct BlockRecord {
    BlockState state = BlockState::recorded;
    // PCs of the block's instructions
    std::vector<isa::addr_t> pcs;
    // PCs at which the run loop entered the block (or the block it replaces),
    // and its first instruction. Only they are entries of the compiled block
    // function.
    std::vector<isa::addr_t> entries;
    // Instructions interpreted inside the block (including missed)
    size_t interpreted = 0;
    // Instructions interpreted because the compiled block has no entry at the
    // PC it was entered at
    size_t missed = 0;
    // Executions as compiled code
    size_t executions = 0;
  };

  struct Batch {
    gcc_jit_context *context = nullptr;
    std::vector<std::unique_ptr<isa::BlockTranslator>> jits;
    size_t n_hot = 0;
  };

  // Most instructions of a known block interpreted at once (threaded
  // dispatch) before the run loop checks for compiled blocks again
  static constexpr size_t max_dispatch_budget = 1024;

  CPU &cpu_;
  gccjit::EntryTablePtr entry_table_ = gccjit::make_entry_table();
  gccjit::JITParent parent_; // Uses entry_table_
  size_t compile_threshold_;
  // Compiles batches off the execution thread. If null (option -s), batches
  // are compiled synchronously on the execution thread.
  std::unique_ptr<gccjit::BackgroundCompiler> background_compiler_;
  // Indexed by block id. The translated code of a block is created with a
  // pointer to it (chaining to compiled blocks), so it is kept apart from
  // records_.
  std::vector<gccjit::InstructionBlock> blocks_;
  std::vector<BlockRecord> records_;
  Batch batch_;
  // The next finished block is a dropped block that became hot
  bool next_block_hot_ = false;
  // Entries of the block it replaces (rerecord_block())
  std::vector<isa::addr_t> next_block_entries_;
  double compile_time_ = 0.0;
  // A compiled block is running (chained blocks included)
  bool in_compiled_code_ = false;

  /**
   * @brief Fetch, decode and execute (and translate, if @a jit records) the
   * instruction at the PC. Instructions of immutable code are decoded only
   * once, through the decode cache.
   */
  auto step(isa::BlockTranslator &jit) -> void;

  /**
   * @brief Execute known blocks, compiled ones natively and the others
   * interpreted, until the PC is outside of them. Finishes the block
   * @a current_jit records first.
   */
  auto run_known_blocks(isa::BlockTranslator &current_jit,
                        isa::BlockTranslator &disabled_jit) -> void;

  /**
   * @brief Interpret the known block @a id, without recording it, and count
   * its instructions towards the compile threshold (if it is not compiled).
   */
  auto interpret_block(size_t id, isa::BlockTranslator &disabled_jit) -> void;

  /**
   * @brief Run the compiled block @a id at cpu.pc. If its function has no
   * entry there, interpret it instead (and record cpu.pc as an entry for
   * when it is recorded again).
   */
  auto run_compiled_block(size_t id, isa::BlockTranslator &disabled_jit)
      -> void;

  /// Add the block recorded by @a jit to the batch and start the next one
  auto finish_block(isa::BlockTranslator &jit) -> void;

  auto new_batch() -> void;

  /// Compile the current batch if it has hot blocks and the background
  /// compiler (if any) is idle. current_jit must not have recorded anything.
  auto maybe_submit_batch(isa::BlockTranslator &current_jit) -> void;

  /// A dropped block became hot: forget it, so it is recorded again
  auto rerecord_block(size_t id) -> void;

  auto install_compiled_blocks() -> void;
  // Install a compiled block: run loop and entry table
  auto install_block(gccjit::InstructionBlock const &block) -> void;
};

#endif
