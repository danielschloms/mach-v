/**
 * @file
 * @brief Static branch prediction (always not taken): the PC of the next
 * instruction is available after PC generation in IF (Pc_p), or after the
 * branch/jump has been resolved (Pc_np) if the previous instruction was a
 * taken branch or a jump.
 * Mach-V port of SoftwareEvalLib's common::StaticBranchPredictModel. Unlike
 * the original, getPc() has no side effects: the branch state is reset when
 * the instruction sets its own Pc_p.
 */

#pragma once

#include <cstdint>

namespace perf::common {

class StaticBranchPredictModel {
public:
  // Trace values: pc, brTarget
  template <typename T> auto getPc(T const &t) const -> uint64_t {
    // A branch is taken if this instruction is at its target
    if (branch_ && static_cast<uint32_t>(t.pc) == branch_target_) {
      return pc_np_;
    }
    return pc_p_;
  }

  template <typename T>
  auto setPc_p([[maybe_unused]] T const &t, uint64_t const time) -> void {
    pc_p_ = time;
    branch_ = false;
  }

  template <typename T> auto setPc_np(T const &t, uint64_t const time) -> void {
    pc_np_ = time;
    branch_ = true;
    branch_target_ = static_cast<uint32_t>(t.brTarget);
  }

private:
  uint64_t pc_p_ = 0;
  uint64_t pc_np_ = 0;
  uint32_t branch_target_ = 0;
  bool branch_ = false;
};

} // namespace perf::common
