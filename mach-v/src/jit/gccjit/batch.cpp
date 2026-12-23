/**
 * @file
 * @author Daniel Schloms
 * @brief Compiles a batch of block functions (one libgccjit child context).
 */

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <jit/gccjit/batch.hpp>
#include <jit/gccjit/names.hpp>
#include <libgccjit.h>
#include <print>
#include <string>
#include <system_error>
#include <vector>

namespace gccjit {

namespace {

// MACHV_JIT_DUMP=<dir>: every batch is written to <dir>/<n>.c (libgccjit's
// C-like dump) and <dir>/<n>.s (its assembly) before it is compiled. A
// debugging aid for comparing the generated code of two simulator versions
// (scripts/regression/diff-jit.py). Kept out of line and out of the run loop,
// so the simulator is compiled the same with or without it.
class JitDump {
public:
  // The directory, created (empty if MACHV_JIT_DUMP is not set)
  [[gnu::cold, gnu::noinline]] static auto init() -> std::string {
    // Read during static initialization: no other threads yet
    auto const *const dir = std::getenv("MACHV_JIT_DUMP");
    if (dir == nullptr) {
      return {};
    }
    auto error = std::error_code{};
    std::filesystem::create_directories(dir, error);
    if (error) {
      std::println(stderr, "[JIT] Error, cannot create {}: {}", dir,
                   error.message());
      std::exit(EXIT_FAILURE);
    }
    std::println("[JIT] Dumping the code of every batch into {}", dir);
    return dir;
  }

  // Batches are compiled one at a time (on the execution thread with -s, or
  // the compiler thread), so the counter needs no synchronization
  [[gnu::cold, gnu::noinline]] static auto write(gcc_jit_context *const context)
      -> void {
    auto const path = std::format("{}/{:06}", dir, count++);
    gcc_jit_context_dump_to_file(context, (path + ".c").c_str(), 0);
    gcc_jit_context_compile_to_file(context, GCC_JIT_OUTPUT_KIND_ASSEMBLER,
                                    (path + ".s").c_str());
  }

  // Set once at startup
  static inline std::string const dir = init();
  // Only the thread that compiles touches it
  static inline size_t count = 0;
};

} // namespace

auto compile_job(CompileJob const &job) -> std::vector<InstructionBlock> {
  auto const start = std::chrono::steady_clock::now();

  if (!JitDump::dir.empty()) [[unlikely]] {
    JitDump::write(job.context);
  }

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
