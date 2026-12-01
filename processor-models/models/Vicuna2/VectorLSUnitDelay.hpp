/**
 * @file
 * @brief Unpack delay of unit-stride loads/stores (vle*, vse*, whole register
 * and mask accesses), per register (batch). The Vicuna2 VLSU accesses a
 * register as VLEN / 32 consecutive memory words. A request whose address is
 * not word aligned is split into two transactions; for unit-stride accesses
 * either all requests are aligned or none (rs1 & 3). Measured against the RTL:
 *   word aligned:  1 cycle per word
 *   unaligned:     3 cycles per word (1 cycle less for the last word)
 * Accesses with EEW < SEW have a fractional EMUL = EEW / SEW * LMUL and only
 * access EMUL * VLEN bits (at least one word). Whole-register accesses
 * (lsWhole) always access a full register per batch.
 * Mach-V port of Vicuna2::VectorLSUnitDelay.
 */

#pragma once

#include <algorithm>
#include <cstdint>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

class VectorLSUnitDelay {
public:
  // Trace values: rs1_data, vtype, lsWidth, lsWhole, batch, nb
  template <typename T> auto getDelay(T const &t) const -> uint64_t {
    auto const n_words = words(t);
    if ((t.rs1_data & (vmem_width / 8 - 1)) == 0) {
      return n_words;
    }
    auto const is_last = t.batch + 1 == t.nb;
    return 3 * n_words - (is_last ? 1 : 0);
  }

private:
  // Memory words per batch (register)
  template <typename T> static auto words(T const &t) -> uint64_t {
    constexpr auto full_words = vlen / vmem_width;
    if (t.lsWhole != 0) {
      return full_words;
    }
    // EMUL * VLEN bits = VLEN * EEW / SEW * LMUL, capped at one register
    uint64_t bits = vlen * t.lsWidth / sew(t.vtype);
    auto const encoded = t.vtype & 0b111;
    bits = (encoded & 0b100) != 0 ? bits >> (8 - encoded) : bits << encoded;
    return std::max<uint64_t>(
        1, std::min<uint64_t>(bits / vmem_width, full_words));
  }
};

} // namespace perf::Vicuna2
