/**
 * @file
 * @brief Register model: time from which each integer register can be read.
 * Mach-V port of SoftwareEvalLib's common::StandardRegisterModel.
 */

#pragma once

#include <array>
#include <cstdint>

namespace perf::common {

class StandardRegisterModel {
public:
  // Trace values: rs1, rs2, rd
  template <typename T> auto getXa(T const &t) -> uint64_t {
    return *Xa_addr(t);
  }
  template <typename T> auto getXb(T const &t) -> uint64_t {
    return *Xb_addr(t);
  }
  template <typename T> auto setXd(T const &t, uint64_t const time) -> void {
    *Xd_addr(t) = time;
  }

  // Storage of the register times, so translated code can access them inline
  template <typename T> auto Xa_addr(T const &t) -> uint64_t * {
    return &ready_[read_index(t.rs1)];
  }
  template <typename T> auto Xb_addr(T const &t) -> uint64_t * {
    return &ready_[read_index(t.rs2)];
  }
  // Writes to x0 go to a sink, which is never read
  template <typename T> auto Xd_addr(T const &t) -> uint64_t * {
    return &ready_[t.rd == 0 || t.rd >= n_regs ? sink : t.rd];
  }

private:
  static constexpr uint64_t n_regs = 32;
  static constexpr uint64_t sink = n_regs;
  static auto read_index(uint64_t const reg) -> uint64_t {
    return reg < n_regs ? reg : 0;
  }
  // x0 is always ready (0)
  std::array<uint64_t, n_regs + 1> ready_{};
};

} // namespace perf::common
