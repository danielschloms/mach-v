/**
 * @file
 * @brief Vicuna2 vector register scoreboard: when each register can be read
 * (RAW) and written again (WAW, checked by the dispatcher).
 *
 * Register indices are per batch (trace values vs1, vs2, vs3, vd of the
 * batch, see the batched pipelines of Vicuna2_Pipeline.corePerfDsl).
 */

#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

class VectorRegisterModel {
public:
  // Trace values: vs1, vs2, vs3, vd, vdRegs, vdSkip, vtype, lsWidth, batch,
  // vMasked

  // --- Operands (RAW) ---
  template <typename T> auto getVs1(T const &t) const -> uint64_t {
    return readable(t.vs1, 1);
  }
  template <typename T> auto getVs2(T const &t) const -> uint64_t {
    return readable(t.vs2, 1);
  }
  template <typename T> auto getVs3(T const &t) const -> uint64_t {
    return readable(t.vs3, 1);
  }
  // Mask register v0 of a masked instruction: unpack waits for a pending
  // write to v0 like for any other source (RTL); 0 if unmasked
  template <typename T> auto getVsMask(T const &t) const -> uint64_t {
    return t.vMasked != 0 ? readable(0, 1) : 0;
  }
  // Index registers (base vs2) of the data register of batch t.batch of an
  // indexed (segment) load/store. The batches walk the NF * LMUL data
  // registers field by field, every field re-reads the same index group.
  // Data register r of a field holds elements [r * VLEN/SEW, (r+1) *
  // VLEN/SEW) (capped at VLMAX for fractional LMUL); their indices (EEW =
  // lsWidth) can span several index registers or share one.
  template <typename T> auto getVsIdx(T const &t) const -> uint64_t {
    auto const elements_per_reg = vlen / sew(t.vtype);
    auto const first = (t.batch % lmul(t.vtype)) * elements_per_reg;
    auto const end = std::min(first + elements_per_reg, vlmax(t.vtype));
    if (end <= first) {
      // Only reachable for reserved vtype settings
      return readable(t.vs2, 1);
    }
    auto const index_bytes = t.lsWidth / 8;
    auto const vlenb = vlen / 8;
    auto const first_reg = first * index_bytes / vlenb;
    auto const last_reg = (end * index_bytes - 1) / vlenb;
    return readable(t.vs2 + first_reg, last_reg - first_reg + 1);
  }

  // --- Destinations ---
  // The dispatcher waits until the vdRegs registers from vd on can be written
  template <typename T> auto getMaxVdGroup(T const &t) const -> uint64_t {
    return max_time(writable_, t.vd, t.vdRegs);
  }
  // Register vd is written at `time`: readable one cycle later (V1 results)
  template <typename T> auto setVd(T const &t, uint64_t const time) -> void {
    if (t.vdSkip == 0) {
      write(t.vd, time + 1, 0);
    }
  }
  // V2 results: the dispatcher only releases a pending write once it has
  // fully retired, 2 cycles after the result is readable (RTL)
  template <typename T> auto setVdV2(T const &t, uint64_t const time) -> void {
    if (t.vdSkip == 0) {
      write(t.vd, time + 1, v2_waw_delay);
    }
  }
  // Reductions: the result is written once at the end
  template <typename T>
  auto setVdFinal(T const &t, uint64_t const time) -> void {
    write(t.vd, time, 0);
  }

private:
  static constexpr uint64_t v2_waw_delay = 2;

  std::array<uint64_t, n_vregs> readable_{};
  std::array<uint64_t, n_vregs> writable_{};

  auto readable(uint64_t const base, uint64_t const count) const -> uint64_t {
    return max_time(readable_, base, count);
  }

  // Out-of-range register indices can only come from illegal instructions:
  // they are not written
  auto write(uint64_t const reg, uint64_t const time, uint64_t const waw_delay)
      -> void {
    if (reg < n_vregs) {
      readable_[reg] = time;
      writable_[reg] = time + waw_delay;
    }
  }

  // Max. time of registers [base, base + count) (at least base), clamped to
  // v31; 0 (no dependency) for out-of-range registers
  static auto max_time(std::array<uint64_t, n_vregs> const &times,
                       uint64_t const base, uint64_t const count) -> uint64_t {
    if (base >= n_vregs) {
      return 0;
    }
    auto const end = std::max(std::min(base + count, n_vregs), base + 1);
    return *std::max_element(times.begin() + static_cast<long>(base),
                             times.begin() + static_cast<long>(end));
  }
};

} // namespace perf::Vicuna2
