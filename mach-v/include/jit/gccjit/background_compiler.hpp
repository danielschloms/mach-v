/**
 * @file
 * @author Daniel Schloms
 * @brief gccjit::BackgroundCompiler, which compiles batches off the execution
 * thread.
 */

#pragma once

#ifndef INTERPRETED

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <jit/gccjit/batch.hpp>
#include <jit/gccjit/names.hpp>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace gccjit {

/**
 * @brief Compiles batches of translation blocks on a worker thread.
 *
 * The execution thread submits finalized batches (GCCJIT::finalize()). The
 * worker only calls compile_job(), which touches only the batch's context, and
 * hands the compiled blocks back for the execution thread to install. One
 * worker, as libgccjit serializes compilations anyway.
 */
class BackgroundCompiler {
public:
  BackgroundCompiler() : worker_([this] -> void { run(); }) {}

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
   * @brief Submit a finalized batch for compilation.
   */
  auto submit(CompileJob job) -> void {
    pending_.fetch_add(1, std::memory_order_relaxed);
    {
      auto const lock = std::scoped_lock(mutex_);
      queue_.push_back(std::move(job));
    }
    cv_.notify_one();
  }

  /**
   * @brief Whether no batch is queued or being compiled. Batches are only
   * submitted when the worker is idle, so that hot blocks collect in the next
   * batch while one is compiled.
   */
  [[nodiscard]] auto idle() const -> bool {
    return pending_.load(std::memory_order_acquire) == 0;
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
      CompileJob job;
      {
        auto lock = std::unique_lock(mutex_);
        cv_.wait(lock, [this] -> bool { return stop_ || !queue_.empty(); });
        if (stop_) {
          return;
        }
        job = std::move(queue_.front());
        queue_.pop_front();
      }

      auto blocks = compile_job(job);

      {
        auto const lock = std::scoped_lock(mutex_);
        for (auto const &block : blocks) {
          compile_time_ += block.comptime;
          results_.push_back(block);
        }
        has_results_.store(true, std::memory_order_release);
      }
      pending_.fetch_sub(1, std::memory_order_release);
    }
  }

  std::mutex mutex_;
  std::condition_variable cv_;
  std::deque<CompileJob> queue_;
  std::vector<InstructionBlock> results_;
  std::atomic<bool> has_results_ = false;
  // Submitted batches that are not compiled yet
  std::atomic<size_t> pending_ = 0;
  double compile_time_ = 0.0;
  bool stop_ = false;
  // Declared last, so all other members are initialized before the worker
  // starts.
  std::thread worker_;
};

} // namespace gccjit

#endif
