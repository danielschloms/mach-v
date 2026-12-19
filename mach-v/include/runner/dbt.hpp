/**
 * @file
 * @author Daniel Schloms
 * @brief Run loop of the DBT simulator (mach-v): tiered execution of
 * translation blocks.
 *
 * Unknown code is interpreted and recorded into translation blocks at the same
 * time. Known blocks are interpreted (without recording them again) until they
 * are hot, then compiled, and from then on executed natively.
 *
 * Blocks are recorded into the current batch, one libgccjit context for many
 * blocks. Once blocks are hot (see JitOptions::compile_threshold), the batch
 * is compiled at once (when the background compiler is idle), so the fixed
 * cost of a compilation is shared. Blocks of the batch that are not hot are
 * dropped without being compiled, and recorded again once they are hot.
 *
 * Has the same interface as Interpreter (interpreter.hpp), so main() uses
 * either one.
 */

#pragma once

#ifndef INTERPRETED

#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <jit/gccjit/background_compiler.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/names.hpp>
#include <jit/gccjit/parent.hpp>
#include <libgccjit.h>
#include <memory>
#include <runner/options.hpp>
#include <vector>

class Dbt {
public:
  /// Call after all memory regions and devices are registered
  Dbt(CPU &cpu, JitOptions const &options);
  Dbt(Dbt const &) = delete;
  Dbt(Dbt &&) = delete;
  auto operator=(Dbt const &) -> Dbt & = delete;
  auto operator=(Dbt &&) -> Dbt & = delete;
  ~Dbt() = default;

  /// Executes instructions until the CPU exits or an instruction fetch fails
  auto run() -> void;

  /// Time spent compiling on the execution thread (synchronous compilation)
  [[nodiscard]] auto compile_time() const -> double { return compile_time_; }

  /// Prints the block and compilation statistics. elapsed: execution time
  auto print_stats(double elapsed) -> void;

  /**
   * @brief Call before leaving main(). A batch that is still compiling is of
   * no use anymore, and waiting for it can take longer than the whole
   * simulation. So in that case, this exits right away with the exit code of
   * the CPU, without joining the compiler thread (which is inside libgccjit)
   * or running static destructors.
   */
  auto finish() -> void;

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
    std::vector<reg_t> pcs;
    // PCs at which the run loop entered the block (or the block it replaces),
    // and its first instruction. Only they are entries of the compiled block
    // function.
    std::vector<reg_t> entries;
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
    std::vector<std::unique_ptr<gccjit::GCCJIT>> jits;
    size_t n_hot = 0;
  };

  // Most instructions of a known block interpreted at once (threaded
  // dispatch) before the run loop checks for compiled blocks again
  static constexpr size_t max_dispatch_budget = 1024;

  CPU &cpu_;
  gccjit::JITParent parent_;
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
  std::vector<reg_t> next_block_entries_;
  double compile_time_ = 0.0;

  /**
   * @brief Fetch, decode and execute (and translate, if @a jit records) the
   * instruction at the PC. Instructions of immutable code are decoded only
   * once, through the decode cache. Returns false on a fetch fault.
   */
  auto step(gccjit::GCCJIT &jit) -> bool;

  /**
   * @brief Execute known blocks, compiled ones natively and the others
   * interpreted, until the PC is outside of them or the CPU exits. Finishes
   * the block @a current_jit records first. Returns false on a fetch fault.
   */
  auto run_known_blocks(gccjit::GCCJIT &current_jit,
                        gccjit::GCCJIT &disabled_jit) -> bool;

  /**
   * @brief Interpret the known block @a id, without recording it, and count
   * its instructions towards the compile threshold (if it is not compiled).
   * Returns false on a fetch fault.
   */
  auto interpret_block(size_t id, gccjit::GCCJIT &disabled_jit) -> bool;

  /**
   * @brief Run the compiled block @a id at cpu.pc. If its function has no
   * entry there, interpret it instead (and record cpu.pc as an entry for
   * when it is recorded again). Returns false on a fetch fault.
   */
  auto run_compiled_block(size_t id, gccjit::GCCJIT &disabled_jit) -> bool;

  /// Add the block recorded by @a jit to the batch and start the next one
  auto finish_block(gccjit::GCCJIT &jit) -> void;

  auto new_batch() -> void;

  /// Compile the current batch if it has hot blocks and the background
  /// compiler (if any) is idle. current_jit must not have recorded anything.
  auto maybe_submit_batch(gccjit::GCCJIT &current_jit) -> void;

  /// A dropped block became hot: forget it, so it is recorded again
  auto rerecord_block(size_t id) -> void;

  auto install_compiled_blocks() -> void;
  // Install a compiled block: run loop and entry table (gccjit::EntryTable)
  auto install_block(gccjit::InstructionBlock const &block) -> void;
};

#endif
