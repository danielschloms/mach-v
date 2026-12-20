/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the CPU class.
 */

#pragma once

#include "softfloat_types.h"
#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <machine/config.hpp>
#include <mmu/mmu.hpp>
#include <string>
#include <unordered_map>
#include <utility/utility.hpp>
#include <vector>

namespace gccjit {
class GCCJIT;
} // namespace gccjit

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic,
// cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

// VLEN (machine/config.hpp), also used unqualified by the V extension
inline constexpr unsigned vlen = machine::vlen;

constexpr auto n_registers = 32;
constexpr auto n_csrs = 4096;
constexpr auto n_vector_registers = 32;
constexpr auto n_vector_field_bytes = (vlen >> 3) * n_vector_registers;

using RegisterFile = std::array<reg_t, n_registers>;
using FloatRegisterFile = std::array<freg_t, n_registers>;
using CSRFile = std::vector<reg_t>;
using VectorField = std::array<uint8_t, n_vector_field_bytes>;

/**
 * @brief Maps guest PCs to translation block ids.
 *
 * This lookup is on the hottest path of DBT execution (once per executed
 * block, and once per interpreted instruction inside a known block), so PCs
 * in the low address range are resolved through a flat, directly indexed
 * table. Other PCs fall back to a hash map.
 */
class PcTargetMap {
public:
  static constexpr auto npos = static_cast<size_t>(-1);

  PcTargetMap() : flat_(flat_entries, 0) {}

  [[nodiscard]] auto find(reg_t const pc) const -> size_t {
    if (pc < flat_limit && (pc & 1U) == 0U) [[likely]] {
      // Entries store id + 1, so that 0 means "no block"
      return static_cast<size_t>(flat_[pc >> 1U]) - 1;
    }
    auto const it = overflow_.find(pc);
    return it == overflow_.end() ? npos : it->second;
  }

  auto set(reg_t const pc, size_t const id) -> void {
    if (pc < flat_limit && (pc & 1U) == 0U && id < flat_max_id) [[likely]] {
      flat_[pc >> 1U] = static_cast<uint32_t>(id + 1);
      return;
    }
    overflow_[pc] = id;
  }

  auto erase(reg_t const pc) -> void {
    if (pc < flat_limit && (pc & 1U) == 0U) [[likely]] {
      flat_[pc >> 1U] = 0;
      return;
    }
    overflow_.erase(pc);
  }

private:
  // Covers the memory (machine/config.hpp). Instructions are at least 2 byte
  // aligned, so one entry per halfword.
  static constexpr reg_t flat_limit = machine::memory_size;
  static constexpr size_t flat_entries = flat_limit >> 1U;
  static constexpr size_t flat_max_id = UINT32_MAX - 1;

  std::vector<uint32_t> flat_;
  std::unordered_map<reg_t, size_t> overflow_;
};

class alignas(64) CPU {
private:
  static auto initial_csrs() -> CSRFile {
    auto csrs = CSRFile(n_csrs, 0);
    csrs[vlenb] = vlen / 8;
    // Until the first vsetvl, vtype is illegal
    csrs[vtype] = reg_t{1} << (machine::xlen - 1);
    return csrs;
  }

public:
  bool exit = false;
  signed_reg_t exit_code = 0;
  reg_t pc = 0;
  uint64_t instruction_count = 0;
  RegisterFile registers{};
  FloatRegisterFile f_registers{};
  CSRFile csrs = initial_csrs();
  // Vector registers v0-v31, each VLEN bits, as one contiguous array (the
  // layout softvector expects)
  alignas(64) VectorField v_registers{};
  PcTargetMap pc_target_map;
#ifndef INTERPRETED
  // The translator that the instruction handlers record into (or a disabled
  // one), set by the DBT before it runs handlers (jit_of())
  gccjit::GCCJIT *jit = nullptr;
#endif

  // LR/SC reservation (A extension): the address of the last lr.w, until the
  // next sc.w
  bool reservation_valid = false;
  reg_t reservation_address = 0;

#ifdef PRINT_ASM
  std::string asm_string;
  std::string reads;
  std::string writes;
#endif

  explicit CPU(reg_t const entry) : pc(entry) {}
  CPU() = default;

  auto reg_ptr(unsigned const reg) -> reg_t * { return registers.data() + reg; }

  auto freg_ptr(unsigned const reg) -> freg_t * {
    return f_registers.data() + reg;
  }

  auto read_reg(unsigned const reg) -> reg_t {
#ifdef PRINT_RW
    reads += std::format("Read {} -> [ 0x{:x} | {} | {} ]\n",
                         abi_name_table[reg], registers[reg], registers[reg],
                         static_cast<signed_reg_t>(registers[reg]));
#endif
    return registers[reg];
  }

  // With FLEN 64, single-precision values are NaN-boxed: the upper 32 bits
  // of the register are all ones. Single-precision operations read a register
  // that is not NaN-boxed as the canonical NaN.
  auto read_freg_f32(unsigned const reg) -> float32_t {
#if MACHV_FLEN == 64
    auto const value = f_registers[reg];
    return float32_t{(value & f32_box) == f32_box ? static_cast<uint32_t>(value)
                                                  : f32_canonical_nan};
#else
    return float32_t{f_registers[reg]};
#endif
  }

#if MACHV_FLEN == 64
  auto read_freg_f64(unsigned const reg) -> float64_t {
    return float64_t{f_registers[reg]};
  }
#endif

  auto read_reg_signed(unsigned const reg) -> signed_reg_t {
#ifdef PRINT_RW
    reads += std::format("Read {} -> [ 0x{:x} | {} | {} ]\n",
                         abi_name_table[reg], registers[reg], registers[reg],
                         static_cast<signed_reg_t>(registers[reg]));
#endif
    return static_cast<signed_reg_t>(registers[reg]);
  }

  auto write_reg(unsigned const reg, reg_t const value) -> void {
    // Writes to the hardwired zero (x0) register are discarded.
    if (reg != zero) {
#ifdef PRINT_RW
      writes +=
          std::format("Write {} <- [ 0x{:x} | {} | {} ]\n", abi_name_table[reg],
                      value, value, static_cast<signed_reg_t>(value));
#endif
      registers[reg] = value;
    }
  }

  auto write_reg_nonzero(unsigned const reg, reg_t const value) -> void {
// Only use for guaranteed non-zero register writes!
#ifdef PRINT_RW
    writes +=
        std::format("Write {} <- [ 0x{:x} | {} | {} ]\n", abi_name_table[reg],
                    value, value, static_cast<signed_reg_t>(value));
#endif
    registers[reg] = value;
  }

  auto write_sreg_i32(unsigned const reg, int32_t value) -> void {
    // Writes to the hardwired zero (x0) register are discarded.
    if (reg != zero) {
      registers[reg] = static_cast<signed_reg_t>(value);
    }
  }

  auto write_freg_f32(unsigned const reg, float32_t const value) -> void {
#if MACHV_FLEN == 64
    f_registers[reg] = f32_box | value.v;
#else
    f_registers[reg] = value.v;
#endif
  }

#if MACHV_FLEN == 64
  auto write_freg_f64(unsigned const reg, float64_t const value) -> void {
    f_registers[reg] = value.v;
  }
#endif

  auto write_pc_abs(reg_t const value) -> void { pc = value; }

  auto write_pc_rel(reg_t const offset) -> void { pc += offset; }
};

// NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic,
// cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)