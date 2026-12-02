/**
 * @file
 * @author Daniel Schloms
 * @brief Compilation of a batch: one libgccjit context with the functions of
 * many translation blocks, compiled (assembled and linked) at once, so that
 * the fixed cost of a compilation is paid once per batch instead of once per
 * block.
 */

#pragma once

#ifndef INTERPRETED

#include <cstddef>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>
#include <string>
#include <vector>

namespace gccjit {

/**
 * @brief A finalized batch: its context and the blocks it exports.
 */
struct CompileJob {
  gcc_jit_context *context = nullptr;
  struct Block {
    size_t id = 0;
    std::string name;
  };
  std::vector<Block> blocks;
};

/**
 * @brief Compile the context of @a job and release it. Only touches the
 * context of the job, so it may run on a different thread than the execution
 * thread. The compilation time is shared equally by the compiled blocks.
 */
auto compile_job(CompileJob const &job) -> std::vector<InstructionBlock>;

} // namespace gccjit

#endif
