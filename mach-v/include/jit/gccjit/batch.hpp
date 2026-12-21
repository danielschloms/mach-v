/**
 * @file
 * @author Daniel Schloms
 * @brief Compilation of a batch: one libgccjit context with many translation
 * blocks, compiled at once to pay the fixed cost of a compilation once.
 */

#pragma once

#ifndef INTERPRETED

#include <cstddef>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>
#include <string>
#include <vector>

namespace gccjit {

/// A finalized batch: its context and the blocks it exports
struct CompileJob {
  gcc_jit_context *context = nullptr; ///< The batch context
  /// An exported block
  struct Block {
    size_t id = 0;    ///< Block id (InstructionBlock::id)
    std::string name; ///< Exported name (GCCJIT::name)
  };
  std::vector<Block> blocks; ///< The exported blocks
};

/// Compile the context of @a job and release it. Touches only that context,
/// so it may run on another thread. The compile time is split equally among
/// the blocks.
auto compile_job(CompileJob const &job) -> std::vector<InstructionBlock>;

} // namespace gccjit

#endif
