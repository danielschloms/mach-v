/**
 * @file
 * @author Daniel Schloms
 * @brief Reserved configurations of the V extension: which vtype and vector
 * registers a load or store can be executed with. Independent of the CPU and
 * the JIT.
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
  };
  Kind kind = Kind::Relative; ///< What it consists of
  int log2_eew = 0;           ///< EEW, see Kind

  auto operator==(Operand const &) const -> bool = default;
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
  Operand vs2{};                        ///< Source
  Overlap vs2_overlap = Overlap::ByEew; ///< Of vd and vs2
  bool masked_v0 = false;               ///< vd may be v0 if masked
  uint32_t n_fields = 1;                ///< Fields of a segment load or store
};

/// A register group with this EEW in bits
constexpr auto fixed(uint32_t const eew) -> Operand {
  return {.kind = Operand::Kind::Fixed, .log2_eew = std::countr_zero(eew)};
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

/// How Constraints apply to one vtype
struct Entry {
  /// Not a possible offset: vd and a source must not overlap
  static constexpr int8_t never = INT8_MIN;

  uint8_t legal = 0;         ///< All EEW and EMUL are supported
  uint8_t vd = 1;            ///< Registers of vd (of one field)
  uint8_t vs2 = 1;           ///< Registers of vs2
  int8_t vs2_offset = never; ///< The allowed vs2 - vd if they overlap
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
  return operand.kind == Operand::Kind::Fixed
             ? operand.log2_eew
             : vtype.log2_sew + operand.log2_eew;
}

/// EMUL = (EEW / SEW) * LMUL
constexpr auto log2_emul(Operand const operand, Vtype const vtype) -> int {
  return log2_eew(operand, vtype) - vtype.log2_sew + vtype.log2_lmul;
}

constexpr auto is_legal(Operand const operand, Vtype const vtype) -> bool {
  auto const eew = log2_eew(operand, vtype);
  auto const emul = log2_emul(operand, vtype);
  return eew >= 3 && eew <= log2_elen && emul >= -3 && emul <= 3;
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
  auto const &[vd, vs2, vs2_overlap, masked_v0, n_fields] = constraints;
  auto const vd_registers = n_group_registers(vd, vtype);
  return {
      .legal = static_cast<uint8_t>(
          vtype.log2_sew <= log2_elen && is_legal(vd, vtype) &&
          is_legal(vs2, vtype) &&
          n_fields * static_cast<uint32_t>(vd_registers) <= max_group),
      .vd = static_cast<uint8_t>(vd_registers),
      .vs2 = static_cast<uint8_t>(n_group_registers(vs2, vtype)),
      .vs2_offset = vs2_overlap == Overlap::ByEew
                        ? overlap_offset(vd, vs2, vtype)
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

/// The bits of a register number that must be 0 for a group of n registers
constexpr auto misaligned(uint32_t const reg, uint32_t const n) -> uint32_t {
  return reg & (n - 1);
}

/// False if vd overlaps a source in a way that is not allowed. If both have the
/// same EEW, aligned groups are the same or do not overlap.
template <Constraints C>
[[gnu::always_inline]] constexpr auto
is_legal_overlap(uint32_t const vd, uint32_t const n_vd, uint32_t const source,
                 uint32_t const n_source, int const offset) -> bool {
  if constexpr (C.vs2_overlap == Overlap::Always ||
                (C.vs2_overlap == Overlap::ByEew && C.vd == C.vs2)) {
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

/// If the instruction can be executed with this (legal) vtype and destination.
/// @a vm is 0 if it is masked.
template <Constraints C>
[[gnu::always_inline]] constexpr auto
is_legal(uint64_t const vtype, uint32_t const vm, uint32_t const vd) -> bool {
  auto const &groups = entry<C>(vtype);
  return groups.legal != 0 && detail::misaligned(vd, groups.vd) == 0 &&
         detail::is_legal_destination<C>(vm, vd, groups.vd);
}

/// Also with this source
template <Constraints C>
[[gnu::always_inline]] constexpr auto
is_legal(uint64_t const vtype, uint32_t const vm, uint32_t const vd,
         uint32_t const vs2) -> bool {
  auto const &groups = entry<C>(vtype);
  return groups.legal != 0 &&
         (detail::misaligned(vd, groups.vd) |
          detail::misaligned(vs2, groups.vs2)) == 0 &&
         detail::is_legal_destination<C>(vm, vd, groups.vd) &&
         detail::is_legal_overlap<C>(vd, groups.vd, vs2, groups.vs2,
                                     groups.vs2_offset);
}

} // namespace vector_constraints
