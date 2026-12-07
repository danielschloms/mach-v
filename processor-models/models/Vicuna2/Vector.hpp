/**
 * @file
 * @brief Vicuna2 configuration and vtype decoding shared by the Vicuna2
 * models and the trace value expressions of CV32E40X_Vicuna2.corePerfDsl.
 */

#pragma once

#include <cstdint>

namespace perf::Vicuna2 {

// VLEN of the simulated hart (Mach-V compile time VLEN)
inline constexpr uint64_t vlen = VLEN;
// Width of a vector lane (VLANE_WIDTH of the RTL)
inline constexpr uint64_t vlane_width = 32;
// Width of the vector memory port
inline constexpr uint64_t vmem_width = 32;
inline constexpr uint64_t n_vregs = 32;

// SEW in bits
constexpr auto sew(uint64_t const vtype) -> uint64_t {
  return uint64_t{8} << ((vtype >> 3) & 0b11);
}

// Encoded LMUL (vlmul), 0..3: LMUL 1..8, 5..7: LMUL 1/8..1/2
constexpr auto vlmul(uint64_t const vtype) -> uint64_t { return vtype & 0b111; }

constexpr auto lmul_is_fractional(uint64_t const encoded) -> bool {
  return (encoded & 0b100) != 0;
}

// Number of registers of a register group (fractional LMUL: 1)
constexpr auto lmul(uint64_t const vtype) -> uint64_t {
  if (lmul_is_fractional(vtype) || (vtype & 0b11) == 0) {
    return 1;
  }
  return uint64_t{1} << (vtype & 0b11);
}

// Fractional LMUL as a right shift of one register: 1/2 -> 1, 1/4 -> 2,
// 1/8 -> 3; LMUL >= 1 -> 0
constexpr auto frac_shift(uint64_t const vtype) -> uint64_t {
  auto const encoded = vlmul(vtype);
  return lmul_is_fractional(encoded) ? 8 - encoded : 0;
}

// Words a single-width V2 operand register is shifted out in
// (vproc_vregunpack.sv: VLEN * LMUL bits at fractional LMUL, at least one)
constexpr auto v2_words(uint64_t const frac_shift) -> uint64_t {
  auto const words = (vlen / vlane_width) >> frac_shift;
  return words == 0 ? 1 : words;
}

// Widening/narrowing: the wide operand (destination or source) has
// EMUL = 2 * LMUL. At fractional LMUL it is a single register (mf2) or part of
// one (mf4), processed in one batch; otherwise one batch per wide register
// (vproc_decoder.sv, OP_WIDENING*/OP_NARROWING: dest_emul = EMUL_1 and
// regs = 1 at LMUL_F2/F4; calib_widen, calib_narrow_frac)
constexpr auto wide_batches(uint64_t const vtype) -> uint64_t {
  return lmul_is_fractional(vlmul(vtype)) ? 1 : 2 * lmul(vtype);
}
// Fraction of a register the wide operand covers, as a shift: mf2 -> 0 (full
// register), mf4 -> 1 (half)
constexpr auto wide_frac_shift(uint64_t const vtype) -> uint64_t {
  auto const shift = frac_shift(vtype);
  return shift > 0 ? shift - 1 : 0;
}

// v2Hold: no hold of pipe 1 after the result write
inline constexpr uint64_t no_v2_hold = ~uint64_t{0};

// Hold of pipe 1 by an integer compare, from its result write to the next V2
// dispatch: the ALU consumes the first word of the old vd (operand 3) at once
// and each further word when a result leaves ex2, so the hold grows with the
// words of vd; with a single word there is none (calib_cmp_hold,
// calib_frac_lmul).
constexpr auto cmp_hold(uint64_t const vtype) -> uint64_t {
  auto const words = v2_words(frac_shift(vtype));
  return words >= 2 ? words : no_v2_hold;
}

// VLMAX = VLEN * LMUL / SEW
constexpr auto vlmax(uint64_t const vtype) -> uint64_t {
  auto const elements_per_reg = vlen / sew(vtype);
  auto const encoded = vlmul(vtype);
  return lmul_is_fractional(encoded) ? elements_per_reg >> (8 - encoded)
                                     : elements_per_reg << encoded;
}

constexpr auto log2(uint64_t value) -> uint64_t {
  uint64_t result = 0;
  value >>= 1;
  while (value != 0) {
    ++result;
    value >>= 1;
  }
  return result;
}

// Number of registers of the data of a unit-stride/strided load or store
// with EEW ls_width (EMUL = EEW / SEW * LMUL, at least 1)
constexpr auto ls_emul(uint64_t const vtype, uint64_t const ls_width)
    -> uint64_t {
  auto const element_width = sew(vtype);
  if (ls_width > element_width) {
    // m8 overflowing is an illegal instruction, not checked
    auto const encoded = vlmul(vtype) + log2(ls_width / element_width);
    return lmul_is_fractional(encoded) ? 1 : uint64_t{1} << (encoded & 0b11);
  }
  if (ls_width < element_width) {
    auto const decrement = log2(element_width / ls_width);
    if (lmul_is_fractional(vtype) || decrement > vlmul(vtype)) {
      return 1;
    }
    return uint64_t{1} << ((vlmul(vtype) - decrement) & 0b11);
  }
  return lmul(vtype);
}

// Share of batch `batch` of `total` cycles, split evenly over `batches`
// batches, the remainder to the first ones
constexpr auto batch_share(uint64_t const total, uint64_t const batch,
                           uint64_t const batches) -> uint64_t {
  if (batches == 0) {
    return total;
  }
  return total / batches + (batch < total % batches ? 1 : 0);
}

// Masked instruction (vm = 0): reads the mask register v0. Also true for
// vmerge/vadc/vsbc/vmadc/vmsbc with v0 as carry or selector
constexpr auto masked(uint64_t const insn) -> uint64_t {
  return ((insn >> 25) & 1) == 0 ? 1 : 0;
}

// Fields of vector load/store and whole register move instructions
constexpr auto nf(uint64_t const insn) -> uint64_t {
  return (insn >> 29) & 0b111;
}
constexpr auto simm5(uint64_t const insn) -> uint64_t {
  return (insn >> 15) & 0b11111;
}
// EEW in bits of a vector load/store (width field)
constexpr auto eew(uint64_t const insn) -> uint64_t {
  switch ((insn >> 12) & 0b111) {
  case 0b101:
    return 16;
  case 0b110:
    return 32;
  case 0b111:
    return 64;
  default:
    return 8;
  }
}

} // namespace perf::Vicuna2
