/**
 * @file
 * @author Daniel Schloms
 * @brief Reserved configurations of the V extension: which vtype and vector
 * registers an instruction can be executed with. Independent of the CPU and the
 * JIT.
 *
 * The constraints of an instruction are described by Constraints: the EEW of
 * its operands and how its destination may overlap its sources. What they mean
 * for each vtype is calculated at compile time (table), so that a check is one
 * lookup and a few comparisons.
 *
 * Not checked here: vill, vstart and frm.
 */

#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace vector_constraints {

inline constexpr auto log2_elen = 6;        ///< ELEN = 64
inline constexpr auto max_group = 8U;       ///< Registers of a group
inline constexpr auto n_registers = 32U;    ///< v0 to v31
inline constexpr std::size_t n_vtypes = 64; ///< Values of vsew and vlmul

/// A vector operand of an instruction
struct Operand {
  /// What an operand consists of
  enum class Kind : uint8_t {
    Relative, ///< Register group, EEW = SEW * 2^log2_eew
    Fixed,    ///< Register group, EEW = 2^log2_eew
    Element,  ///< Element 0 of a register, EEW = SEW * 2^log2_eew
    Mask,     ///< Mask register, EEW = 1
  };
  Kind kind = Kind::Relative; ///< What it consists of
  int log2_eew = 0;           ///< EEW, see Kind

  auto operator==(Operand const &) const -> bool = default;
};

/// SEW that an instruction supports
enum class Sew : uint8_t {
  Any,       ///< All
  Fp,        ///< With a FP format: 16 to 64
  FpWidened, ///< With a FP format, also for 2 * SEW: 16 and 32
};

/// Whether vd may overlap a source
enum class Overlap : uint8_t {
  ByEew,  ///< If their EEWs allow it
  Never,  ///< No
  Always, ///< Yes: vd is not written (stores)
};

/// The constraints of an instruction
struct Constraints {
  Operand vd{};                         ///< Destination, or the data of a store
  Operand vs2{};                        ///< First source
  Operand vs1{};                        ///< Second source
  Overlap vs2_overlap = Overlap::ByEew; ///< Of vd and vs2
  Overlap vs1_overlap = Overlap::ByEew; ///< Of vd and vs1
  bool masked_v0 = false;               ///< vd may be v0 if masked
  Sew sew = Sew::Any;                   ///< Supported SEW
  uint32_t n_fields = 1;                ///< Fields of a segment load or store
};

/// A register group with EEW = 2 * SEW
constexpr auto twice() -> Operand { return {.log2_eew = 1}; }

/// Element 0 of a register
constexpr auto element() -> Operand { return {.kind = Operand::Kind::Element}; }

/// Element 0 of a register with EEW = 2 * SEW
constexpr auto twice_element() -> Operand {
  return {.kind = Operand::Kind::Element, .log2_eew = 1};
}

/// A mask register
constexpr auto mask() -> Operand { return {.kind = Operand::Kind::Mask}; }

/// A register group with this EEW in bits
constexpr auto fixed(uint32_t const eew) -> Operand {
  return {.kind = Operand::Kind::Fixed, .log2_eew = std::countr_zero(eew)};
}

/// vadd.vv: all operands have EEW = SEW
constexpr auto single() -> Constraints { return {}; }

/// vwadd.vv: vd is twice as wide as the sources
constexpr auto widening() -> Constraints { return {.vd = twice()}; }

/// vwadd.wv: vd and vs2 are twice as wide as vs1
constexpr auto widening_wide() -> Constraints {
  return {.vd = twice(), .vs2 = twice()};
}

/// vnsrl.wv: vs2 is twice as wide as vd and vs1
constexpr auto narrowing() -> Constraints { return {.vs2 = twice()}; }

/// vmseq.vv: vd is a mask
constexpr auto compare() -> Constraints {
  return {.vd = mask(), .masked_v0 = true};
}

/// vredsum.vs: vd and vs1 are elements
constexpr auto reduction() -> Constraints {
  return {.vd = element(), .vs1 = element(), .masked_v0 = true};
}

/// vwredsum.vs: vd and vs1 are elements, twice as wide as vs2
constexpr auto widening_reduction() -> Constraints {
  return {.vd = twice_element(), .vs1 = twice_element(), .masked_v0 = true};
}

/// vrgather.vv, vslideup.vx: vd must not overlap the sources
constexpr auto no_overlap() -> Constraints {
  return {.vs2_overlap = Overlap::Never, .vs1_overlap = Overlap::Never};
}

/// vrgatherei16.vv: the indices (vs1) have EEW = 16
constexpr auto gather_16() -> Constraints {
  return {.vs1 = fixed(16),
          .vs2_overlap = Overlap::Never,
          .vs1_overlap = Overlap::Never};
}

/// vcompress.vm: vs1 is a mask
constexpr auto compress() -> Constraints {
  return {.vs1 = mask(),
          .vs2_overlap = Overlap::Never,
          .vs1_overlap = Overlap::Never};
}

/// viota.m: vs2 is a mask
constexpr auto iota() -> Constraints {
  return {.vs2 = mask(), .vs2_overlap = Overlap::Never};
}

/// vmsbf.m: vd and vs2 are masks
constexpr auto mask_set() -> Constraints {
  return {.vd = mask(), .vs2 = mask(), .vs2_overlap = Overlap::Never};
}

/// vmv.s.x: only element 0 of a register
constexpr auto scalar_move() -> Constraints {
  return {
      .vd = element(), .vs2 = element(), .vs1 = element(), .masked_v0 = true};
}

/// vzext.vf2: vs2 is narrower than vd by a factor of 2^log2_factor
constexpr auto extension(int const log2_factor) -> Constraints {
  return {.vs2 = {.log2_eew = -log2_factor}};
}

/// vle<eew>.v, vlseg<n_fields>e<eew>.v
constexpr auto load(uint32_t const eew, uint32_t const n_fields)
    -> Constraints {
  return {.vd = fixed(eew), .n_fields = n_fields};
}

/// vse<eew>.v, vsseg<n_fields>e<eew>.v
constexpr auto store(uint32_t const eew, uint32_t const n_fields)
    -> Constraints {
  return {.vd = fixed(eew), .masked_v0 = true, .n_fields = n_fields};
}

/// vluxei<eew>.v, vluxseg<n_fields>ei<eew>.v: vs2 are the indices
constexpr auto indexed_load(uint32_t const eew, uint32_t const n_fields)
    -> Constraints {
  return {.vs2 = fixed(eew),
          .vs2_overlap = n_fields == 1 ? Overlap::ByEew : Overlap::Never,
          .n_fields = n_fields};
}

/// vsuxei<eew>.v, vsuxseg<n_fields>ei<eew>.v: vs2 are the indices
constexpr auto indexed_store(uint32_t const eew, uint32_t const n_fields)
    -> Constraints {
  return {.vs2 = fixed(eew),
          .vs2_overlap = Overlap::Always,
          .masked_v0 = true,
          .n_fields = n_fields};
}

/// The FP instruction with the operands of an integer instruction
constexpr auto fp(Constraints constraints) -> Constraints {
  auto const wide = [](Operand const operand) -> bool {
    return operand.log2_eew == 1;
  };
  constraints.sew =
      wide(constraints.vd) || wide(constraints.vs2) ? Sew::FpWidened : Sew::Fp;
  return constraints;
}

/// How Constraints apply to one vtype
struct Entry {
  /// Not a possible offset: vd and a source must not overlap
  static constexpr int8_t never = INT8_MIN;

  uint8_t legal = 0;         ///< SEW and all EEW and EMUL are supported
  uint8_t vd = 1;            ///< Registers of vd (of one field)
  uint8_t vs2 = 1;           ///< Registers of vs2
  uint8_t vs1 = 1;           ///< Registers of vs1
  int8_t vs2_offset = never; ///< The allowed vs2 - vd if they overlap
  int8_t vs1_offset = never; ///< The allowed vs1 - vd if they overlap
};

namespace detail {

/// SEW and LMUL of a vtype
struct Vtype {
  int log2_sew;
  int log2_lmul;
};

constexpr auto decode(std::size_t const vtype) -> Vtype {
  auto const vlmul = static_cast<int>(vtype & 0x7U);
  return {.log2_sew = 3 + static_cast<int>((vtype >> 3) & 0x7U),
          .log2_lmul = vlmul < 4 ? vlmul : vlmul - 8};
}

constexpr auto log2_eew(Operand const operand, Vtype const vtype) -> int {
  switch (operand.kind) {
  case Operand::Kind::Fixed:
    return operand.log2_eew;
  case Operand::Kind::Mask:
    return 0;
  default:
    return vtype.log2_sew + operand.log2_eew;
  }
}

constexpr auto is_group(Operand const operand) -> bool {
  return operand.kind == Operand::Kind::Relative ||
         operand.kind == Operand::Kind::Fixed;
}

/// EMUL = (EEW / SEW) * LMUL, 1 for a single register
constexpr auto log2_emul(Operand const operand, Vtype const vtype) -> int {
  return is_group(operand)
             ? log2_eew(operand, vtype) - vtype.log2_sew + vtype.log2_lmul
             : 0;
}

constexpr auto is_legal(Operand const operand, Vtype const vtype) -> bool {
  auto const eew = log2_eew(operand, vtype);
  auto const emul = log2_emul(operand, vtype);
  return (operand.kind == Operand::Kind::Mask ||
          (eew >= 3 && eew <= log2_elen)) &&
         emul >= -3 && emul <= 3;
}

constexpr auto is_legal(Sew const sew, Vtype const vtype) -> bool {
  switch (sew) {
  case Sew::Fp:
    return vtype.log2_sew >= 4;
  case Sew::FpWidened:
    return vtype.log2_sew == 4 || vtype.log2_sew == 5;
  default:
    return true;
  }
}

constexpr auto n_group_registers(Operand const operand, Vtype const vtype)
    -> int {
  return 1 << std::clamp(log2_emul(operand, vtype), 0, 3);
}

/// The allowed offset of a source from vd if they overlap ("Vector Operands" in
/// the specification)
constexpr auto overlap_offset(Operand const vd, Operand const source,
                              Vtype const vtype) -> int8_t {
  if (log2_eew(vd, vtype) <= log2_eew(source, vtype)) {
    // The same group, or the lowest-numbered part of the source
    return 0;
  }
  // The highest-numbered part of vd
  return log2_emul(source, vtype) < 0
             ? Entry::never
             : static_cast<int8_t>(n_group_registers(vd, vtype) -
                                   n_group_registers(source, vtype));
}

constexpr auto make_entry(Constraints const &constraints, Vtype const vtype)
    -> Entry {
  auto const &[vd, vs2, vs1, vs2_overlap, vs1_overlap, masked_v0, sew,
               n_fields] = constraints;
  auto const vd_registers = n_group_registers(vd, vtype);
  return {
      .legal = static_cast<uint8_t>(
          vtype.log2_sew <= log2_elen && is_legal(sew, vtype) &&
          is_legal(vd, vtype) && is_legal(vs2, vtype) && is_legal(vs1, vtype) &&
          n_fields * static_cast<uint32_t>(vd_registers) <= max_group),
      .vd = static_cast<uint8_t>(vd_registers),
      .vs2 = static_cast<uint8_t>(n_group_registers(vs2, vtype)),
      .vs1 = static_cast<uint8_t>(n_group_registers(vs1, vtype)),
      .vs2_offset = vs2_overlap == Overlap::ByEew
                        ? overlap_offset(vd, vs2, vtype)
                        : Entry::never,
      .vs1_offset = vs1_overlap == Overlap::ByEew
                        ? overlap_offset(vd, vs1, vtype)
                        : Entry::never,
  };
}

template <Constraints C>
consteval auto make_table() -> std::array<Entry, n_vtypes> {
  auto entries = std::array<Entry, n_vtypes>{};
  for (auto index = std::size_t{0}; index < n_vtypes; ++index) {
    entries.at(index) = make_entry(C, decode(index));
  }
  return entries;
}

template <Constraints C> inline constexpr auto table = make_table<C>();

/// If vsetvl accepts a vtype (otherwise it sets vill)
constexpr auto is_supported(Vtype const vtype) -> bool {
  return vtype.log2_sew <= log2_elen && vtype.log2_lmul >= -3 &&
         vtype.log2_sew <= log2_elen + std::min(vtype.log2_lmul, 0);
}

/// If an instruction can be executed with every vtype that vsetvl accepts
template <Constraints C> consteval auto is_always_legal() -> bool {
  for (auto index = std::size_t{0}; index < n_vtypes; ++index) {
    if (is_supported(decode(index)) && table<C>.at(index).legal == 0) {
      return false;
    }
  }
  return true;
}

/// The bits of a register number that must be 0 for a group of n registers
constexpr auto misaligned(uint32_t const reg, uint32_t const n) -> uint32_t {
  return reg & (n - 1);
}

/// Registers of vs2. The same as those of vd if the operands are the same, so
/// that the compiler tests the alignment of both at once.
template <Constraints C> constexpr auto n_vs2(Entry const &groups) -> uint32_t {
  return C.vs2 == C.vd ? groups.vd : groups.vs2;
}

/// Registers of vs1, see n_vs2()
template <Constraints C> constexpr auto n_vs1(Entry const &groups) -> uint32_t {
  return C.vs1 == C.vd ? groups.vd : groups.vs1;
}

/// False if vd overlaps a source in a way that is not allowed. If both have the
/// same EEW, aligned groups are the same or do not overlap.
template <Constraints C, Operand Source, Overlap Allowed>
[[gnu::always_inline]] constexpr auto
is_legal_overlap(uint32_t const vd, uint32_t const n_vd, uint32_t const source,
                 uint32_t const n_source, int const offset) -> bool {
  if constexpr (Allowed == Overlap::Always ||
                (Allowed == Overlap::ByEew &&
                 (C.vd == Source || C.vd.kind == Operand::Kind::Element))) {
    return true;
  } else {
    auto const n_all = n_vd * C.n_fields;
    return vd + n_all <= source || source + n_source <= vd ||
           static_cast<int>(source) - static_cast<int>(vd) == offset;
  }
}

/// False for v0 of a masked instruction, and fields after v31
template <Constraints C>
[[gnu::always_inline]] constexpr auto
is_legal_destination(uint32_t const vm, uint32_t const vd, uint32_t const n_vd)
    -> bool {
  return (C.masked_v0 || (vm | vd) != 0) &&
         (C.n_fields == 1 || vd + (C.n_fields * n_vd) <= n_registers);
}

} // namespace detail

/// The entry of a legal vtype
template <Constraints C>
[[gnu::always_inline]] constexpr auto entry(uint64_t const vtype)
    -> Entry const & {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
  return detail::table<C>[vtype % n_vtypes];
}

/// If the instruction can be executed with this (legal) vtype
template <Constraints C>
[[gnu::always_inline]] constexpr auto is_legal(uint64_t const vtype) -> bool {
  return detail::is_always_legal<C>() || entry<C>(vtype).legal != 0;
}

/// Also with this destination. @a vm is 0 if the instruction is masked.
template <Constraints C>
[[gnu::always_inline]] constexpr auto
is_legal(uint64_t const vtype, uint32_t const vm, uint32_t const vd) -> bool {
  auto const &groups = entry<C>(vtype);
  return is_legal<C>(vtype) && detail::misaligned(vd, groups.vd) == 0 &&
         detail::is_legal_destination<C>(vm, vd, groups.vd);
}

/// Also with this source
template <Constraints C>
[[gnu::always_inline]] constexpr auto
is_legal(uint64_t const vtype, uint32_t const vm, uint32_t const vd,
         uint32_t const vs2) -> bool {
  auto const &groups = entry<C>(vtype);
  return is_legal<C>(vtype) &&
         (detail::misaligned(vd, groups.vd) |
          detail::misaligned(vs2, detail::n_vs2<C>(groups))) == 0 &&
         detail::is_legal_destination<C>(vm, vd, groups.vd) &&
         detail::is_legal_overlap<C, C.vs2, C.vs2_overlap>(
             vd, groups.vd, vs2, groups.vs2, groups.vs2_offset);
}

/// Also with this second source
template <Constraints C>
[[gnu::always_inline]] constexpr auto
is_legal(uint64_t const vtype, uint32_t const vm, uint32_t const vd,
         uint32_t const vs2, uint32_t const vs1) -> bool {
  auto const &groups = entry<C>(vtype);
  return is_legal<C>(vtype) &&
         (detail::misaligned(vd, groups.vd) |
          detail::misaligned(vs2, detail::n_vs2<C>(groups)) |
          detail::misaligned(vs1, detail::n_vs1<C>(groups))) == 0 &&
         detail::is_legal_destination<C>(vm, vd, groups.vd) &&
         detail::is_legal_overlap<C, C.vs2, C.vs2_overlap>(
             vd, groups.vd, vs2, groups.vs2, groups.vs2_offset) &&
         detail::is_legal_overlap<C, C.vs1, C.vs1_overlap>(
             vd, groups.vd, vs1, groups.vs1, groups.vs1_offset);
}

} // namespace vector_constraints
