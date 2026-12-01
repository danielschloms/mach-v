/**
 * @file
 * @brief Trace values of CV32E40X_Vicuna2.corePerfDsl that are computed from
 * the architectural state before an instruction executes.
 */

#pragma once

#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <models/Vicuna2/Vector.hpp>

namespace perf::Vicuna2 {

namespace detail {

constexpr auto vtype_csr = 0xC21;
constexpr auto vlenb_csr = 0xC22;

inline auto vreg_byte(CPU const &cpu, uint64_t const index) -> uint8_t {
  return index < cpu.v_registers.size() ? cpu.v_registers[index] : 0;
}

// VLMAX as computed by the ETISS trace (from the vtype and vlenb CSRs)
inline auto trace_vlmax(CPU const &cpu) -> uint32_t {
  auto const vt = static_cast<uint32_t>(cpu.csrs[vtype_csr]);
  auto const bytes = static_cast<uint32_t>(cpu.csrs[vlenb_csr]);
  auto n = (bytes * 8) >> (3 + ((vt >> 3) & 3));
  auto const lm = vt & 7;
  return lm < 4 ? n << lm : n >> (8 - lm);
}

} // namespace detail

/**
 * @brief Unaligned element addresses of an element-wise (strided or
 * segment) access, traced as lsUnaligned = (count << 1) | last unaligned.
 * Field f, element i is at base + f * eew_bytes + i * stride. Vicuna2 always
 * accesses VLMAX elements per field.
 */
inline auto ls_unaligned_strided(CPU const &cpu, uint64_t const rs1,
                                 uint64_t const eew_bytes,
                                 uint64_t const stride, uint64_t const fields)
    -> uint64_t {
  auto const n = detail::trace_vlmax(cpu);
  auto const base = static_cast<uint32_t>(cpu.registers[rs1]);
  auto const step = static_cast<int32_t>(stride);
  uint64_t unaligned = 0;
  uint32_t address = 0;
  for (uint32_t f = 0; f < fields; ++f) {
    for (uint32_t i = 0; i < n; ++i) {
      address = base + f * static_cast<uint32_t>(eew_bytes) +
                i * static_cast<uint32_t>(step);
      unaligned += (address & 3) != 0;
    }
  }
  return (unaligned << 1) | ((address & 3) != 0);
}

/**
 * @brief Same for indexed accesses: field f, element i is at
 * base + f * SEW bytes + index i (index_bytes wide) of register group vs2.
 */
inline auto ls_unaligned_indexed(CPU const &cpu, uint64_t const rs1,
                                 uint64_t const vs2, uint64_t const index_bytes,
                                 uint64_t const fields) -> uint64_t {
  auto const n = detail::trace_vlmax(cpu);
  auto const vt = static_cast<uint32_t>(cpu.csrs[detail::vtype_csr]);
  auto const bytes = static_cast<uint32_t>(cpu.csrs[detail::vlenb_csr]);
  auto const base = static_cast<uint32_t>(cpu.registers[rs1]);
  auto const element_bytes = uint32_t{1} << ((vt >> 3) & 3);
  auto const vs2_offset = vs2 * bytes;
  uint64_t unaligned = 0;
  uint32_t address = 0;
  for (uint32_t f = 0; f < fields; ++f) {
    for (uint32_t i = 0; i < n; ++i) {
      uint32_t index = 0;
      for (uint32_t k = 0; k < index_bytes; ++k) {
        index |= static_cast<uint32_t>(
                     detail::vreg_byte(cpu, vs2_offset + i * index_bytes + k))
                 << (8 * k);
      }
      address = base + f * element_bytes + index;
      unaligned += (address & 3) != 0;
    }
  }
  return (unaligned << 1) | ((address & 3) != 0);
}

/**
 * @brief vcompress.vm: number of inactive bits of the selection mask vs1
 * within VLMAX.
 */
inline auto compress_inactive(CPU const &cpu, uint64_t const vs1) -> uint64_t {
  auto const n = detail::trace_vlmax(cpu);
  auto const bytes = static_cast<uint32_t>(cpu.csrs[detail::vlenb_csr]);
  auto const mask_offset = vs1 * bytes;
  uint64_t inactive = 0;
  for (uint32_t i = 0; i < n; ++i) {
    auto const byte = detail::vreg_byte(cpu, mask_offset + (i >> 3));
    inactive += ((byte >> (i & 7)) & 1) == 0;
  }
  return inactive;
}

} // namespace perf::Vicuna2
