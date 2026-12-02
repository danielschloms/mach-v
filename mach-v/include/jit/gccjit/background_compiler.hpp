/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides a background thread that compiles finalized
 * translation blocks, so that compilation is taken off the execution thread.
 */

#pragma once

#ifndef INTERPRETED

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <jit/gccjit/gccjit.hpp>
#include <jit/gccjit/names.hpp>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace gccjit {

/**
 * @brief Compiles translation blocks on a worker thread.
 *
 * The execution thread finalizes a block (see GCCJIT::finalize()) and submits
 * it. The worker only calls GCCJIT::compile_finalized(), which touches nothing
 * but the block's own child context. Compiled blocks are handed back to the
 * execution thread, which installs them, so the translation block vector is
 * only ever modified by the execution thread.
 *
 * Note that libgccjit serializes compilations internally, so more than one
 * worker would not help.
 */
class BackgroundCompiler {
public:
  BackgroundCompiler() : worker_([this]() -> void { run(); }) {}

  BackgroundCompiler(BackgroundCompiler const &) = delete;
  BackgroundCompiler(BackgroundCompiler &&) = delete;
  auto operator=(BackgroundCompiler const &) -> BackgroundCompiler & = delete;
  auto operator=(BackgroundCompiler &&) -> BackgroundCompiler & = delete;

  ~BackgroundCompiler() {
    {
      auto const lock = std::scoped_lock(mutex_);
      stop_ = true;
      // Blocks that have not started compiling are no longer needed
      queue_.clear();
    }
    cv_.notify_one();
    worker_.join();
  }

  /**
   * @brief Submit a finalized JIT for compilation.
   */
  auto submit(std::unique_ptr<GCCJIT> jit) -> void {
    {
      auto const lock = std::scoped_lock(mutex_);
      queue_.push_back(std::move(jit));
    }
    cv_.notify_one();
  }

  /**
   * @brief Cheap check whether compiled blocks are waiting to be installed.
   */
  [[nodiscard]] auto has_results() const -> bool {
    return has_results_.load(std::memory_order_acquire);
  }

  /**
   * @brief Take all compiled blocks that have not been taken yet.
   */
  auto take_results() -> std::vector<InstructionBlock> {
    auto results = std::vector<InstructionBlock>{};
    auto const lock = std::scoped_lock(mutex_);
    results.swap(results_);
    has_results_.store(false, std::memory_order_relaxed);
    return results;
  }

  /**
   * @brief Total time the worker spent compiling.
   */
  [[nodiscard]] auto compile_time() -> double {
    auto const lock = std::scoped_lock(mutex_);
    return compile_time_;
  }

private:
  auto run() -> void {
    while (true) {
      auto jit = std::unique_ptr<GCCJIT>{};
      {
        auto lock = std::unique_lock(mutex_);
        cv_.wait(lock, [this]() -> bool { return stop_ || !queue_.empty(); });
        if (stop_) {
          return;
        }
        jit = std::move(queue_.front());
        queue_.pop_front();
      }

      auto block = jit->compile_finalized();
      jit.reset();

      {
        auto const lock = std::scoped_lock(mutex_);
        compile_time_ += block.comptime;
        results_.push_back(block);
        has_results_.store(true, std::memory_order_release);
      }
    }
  }

  std::mutex mutex_;
  std::condition_variable cv_;
  std::deque<std::unique_ptr<GCCJIT>> queue_;
  std::vector<InstructionBlock> results_;
  std::atomic<bool> has_results_ = false;
  double compile_time_ = 0.0;
  bool stop_ = false;
  // Declared last, so all other members are initialized before the worker
  // starts.
  std::thread worker_;
};

} // namespace gccjit

#endif
