/**
 * @file
 * @author Daniel Schloms
 * @brief Compiles a batch of block functions (one libgccjit child context).
 */

#include <chrono>
#include <cstdlib>
#include <jit/gccjit/batch.hpp>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>
#include <print>
#include <vector>

namespace gccjit {

auto compile_job(CompileJob const &job) -> std::vector<InstructionBlock> {
  auto const start = std::chrono::steady_clock::now();

  auto *const result = gcc_jit_context_compile(job.context);
  gcc_jit_context_release(job.context);
  if (result == nullptr) {
    std::println("[JIT] Error, compilation failed");
    std::exit(EXIT_FAILURE);
  }

  auto const elapsed =
      std::chrono::duration<double>{std::chrono::steady_clock::now() - start}
          .count();
  auto const share = elapsed / static_cast<double>(job.blocks.size());

  auto blocks = std::vector<InstructionBlock>{};
  blocks.reserve(job.blocks.size());
  for (auto const &block : job.blocks) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto *const fun = reinterpret_cast<BlockFunction>(
        gcc_jit_result_get_code(result, block.name.c_str()));
    if (fun == nullptr) {
      std::println("[JIT] Error, {} not found in the compiled batch",
                   block.name);
      std::exit(EXIT_FAILURE);
    }
    blocks.push_back(InstructionBlock{
        .is_compiled = true,
        .id = block.id,
        .comptime = share,
        .f = fun,
        // Shared by all blocks of the batch, never released
        .jit_result = result,
    });
  }
  return blocks;
}

} // namespace gccjit
