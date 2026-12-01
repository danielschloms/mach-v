/**
 * @file
 * @brief Signals between the CV32E40X scalar core and the Vicuna2 vector
 * unit (all times are cycles from which the signal releases its waiters).
 */

#pragma once

#include <cstdint>

namespace perf::Vicuna2 {

class VectorUnitSignals {
public:
  // Trace values: csrAddr

  // The scalar pipeline is blocked by a vector instruction until it has
  // written back (scalar result or memory access)
  template <typename T>
  auto getWbFreeSignal(T const & /*t*/) const -> uint64_t {
    return wb_free_;
  }
  template <typename T>
  auto setWbFreeSignal(T const & /*t*/, uint64_t const time) -> void {
    wb_free_ = time + 1;
  }

  // vset* releases the following instructions
  template <typename T> auto getVsetSignal(T const & /*t*/) const -> uint64_t {
    return vset_;
  }
  template <typename T>
  auto setVsetSignal(T const & /*t*/, uint64_t const time) -> void {
    vset_ = time + 1;
  }

  // CSR instructions on vector CSRs are executed by the vector unit; the
  // next instruction offloaded to it is issued one cycle later than usual
  // (RTL: csr_access_stall in vproc_core). `time` is the CSR instruction's ID
  // time; the next vector instruction can leave ID one cycle after it.
  template <typename T> auto getVCsrSignal(T const & /*t*/) const -> uint64_t {
    return vcsr_;
  }
  template <typename T>
  auto setVCsrSignal(T const &t, uint64_t const time) -> void {
    if (is_vector_csr(t.csrAddr)) {
      vcsr_ = time + 2;
    }
  }

  // Instructions are only dispatched after the previous one has committed
  template <typename T>
  auto getCommitSignal(T const & /*t*/) const -> uint64_t {
    return commit_;
  }
  template <typename T>
  auto setCommitSignal(T const & /*t*/, uint64_t const time) -> void {
    commit_ = time;
  }

private:
  uint64_t wb_free_ = 0;
  uint64_t vset_ = 0;
  uint64_t vcsr_ = 0;
  uint64_t commit_ = 0;

  // vstart, vxsat, vxrm, vcsr, vl, vtype, vlenb
  static constexpr auto is_vector_csr(uint64_t const csr) -> bool {
    return (csr >= 0x008 && csr <= 0x00A) || csr == 0x00F ||
           (csr >= 0xC20 && csr <= 0xC22);
  }
};

} // namespace perf::Vicuna2
