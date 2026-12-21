/**
 * @file
 * @author Daniel Schloms
 * @brief Compact binary timing trace (MVTR), written instead of the CSV when
 * MACHV_PERF_TRACE does not end in ".csv".
 *
 * Self-describing, so it works for any model (any number and names of stages):
 *
 * @verbatim
 * file   := "MVTR" | u8 version | u8 kind | u8 n_cols
 *           | n_cols x (u8 len, name) | record*
 * kind   := 0 (RTL retire trace: PC, cycle)
 *         | 1 (model timing trace: PC, stages)
 * record := zz(pc - prev_pc) | uvar(mask)
 *           | for each set bit i: zz(v_i - prev_i)
 * @endverbatim
 *
 * One record per retired instruction. uvar is LEB128, zz is ZigZag. Column 0
 * is "PC"; bit i of mask: value column i + 1 changed since the previous
 * record (the mask has one bit per value column). Spec and reader:
 * doc/trace-format.md and scripts/compare/tracefmt.py in the mach-v-perf
 * workspace; the Vicuna2 testbench writes kind 0.
 */

#pragma once

#include <array>
#include <assert.h>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace perf::trace {

inline constexpr std::array<char, 4> magic{'M', 'V', 'T', 'R'}; ///< File magic
inline constexpr uint8_t version = 1;     ///< Format version
inline constexpr uint8_t kind_timing = 1; ///< Kind of a model timing trace

/// ZigZag encoding: small magnitudes become small unsigned values
[[nodiscard]] constexpr auto zigzag(int64_t const value) -> uint64_t {
  return (static_cast<uint64_t>(value) << 1U) ^
         static_cast<uint64_t>(value >> 63); // NOLINT(hicpp-signed-bitwise)
}

/// Append the LEB128 encoding of @a value, return the new end
constexpr auto put_uvar(uint8_t *out, uint64_t value) -> uint8_t * {
  while (value >= 0x80U) {
    *out++ = static_cast<uint8_t>(value | 0x80U);
    value >>= 7U;
  }
  *out++ = static_cast<uint8_t>(value);
  return out;
}

/// Writer of one timing trace with N value columns (the stages)
template <size_t N> class Writer {
public:
  /// Write the file header, with the stage @a names
  auto header(std::FILE *const file, std::array<char const *, N> const &names)
      -> void {
    std::fwrite(magic.data(), 1, magic.size(), file);
    std::array<uint8_t, 3> const head{version, kind_timing,
                                      static_cast<uint8_t>(N + 1)};
    std::fwrite(head.data(), 1, head.size(), file);
    put_name(file, "PC");
    for (auto const *const name : names) {
      put_name(file, name);
    }
  }

  /// Write the record of an instruction at @a pc with stage times @a values
  auto record(std::FILE *const file, uint64_t const pc,
              std::array<uint64_t, N> const &values) -> void {
    // PC delta + mask + all deltas, 10 bytes each at most
    static_assert(N > 0, "Number of traced stages must be > 0");
    std::array<uint8_t, (10 * (N + 1)) + ((N + 6) / 7)> buffer{};
    auto *out = buffer.data();
    out = put_uvar(out, zigzag(static_cast<int64_t>(pc - prev_pc_)));
    prev_pc_ = pc;
    std::bitset<N> mask;
    for (size_t i = 0; i < N; ++i) {
      mask[i] = values[i] != prev_[i];
    }
    out = put_mask(out, mask);
    for (size_t i = 0; i < N; ++i) {
      if (mask[i]) {
        out = put_uvar(out, zigzag(static_cast<int64_t>(values[i] - prev_[i])));
        prev_[i] = values[i];
      }
    }
    std::fwrite(buffer.data(), 1, static_cast<size_t>(out - buffer.data()),
                file);
  }

private:
  static auto put_name(std::FILE *const file, std::string_view const name)
      -> void {
    std::fputc(static_cast<int>(name.size()), file);
    std::fwrite(name.data(), 1, name.size(), file);
  }

  // LEB128 of a bitset of any width
  static auto put_mask(uint8_t *out, std::bitset<N> const &mask) -> uint8_t * {
    size_t top = N;
    while (top > 0 && !mask[top - 1]) {
      --top;
    }
    size_t bit = 0;
    do {
      uint8_t byte = 0;
      for (size_t i = 0; i < 7 && bit + i < N; ++i) {
        byte |= static_cast<uint8_t>(mask[bit + i]) << i;
      }
      bit += 7;
      *out++ = static_cast<uint8_t>(byte | (bit < top ? 0x80U : 0U));
    } while (bit < top);
    return out;
  }

  uint64_t prev_pc_ = 0;
  std::array<uint64_t, N> prev_{};
};

} // namespace perf::trace
