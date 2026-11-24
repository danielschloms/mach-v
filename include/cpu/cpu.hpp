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
#include <mmu/mmu.hpp>
#include <string>
#include <unordered_map>
#include <utility/utility.hpp>
#include <vector>

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic,
// cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

consteval auto is_legal_vlen(unsigned const vlen) -> bool {
  static constexpr auto min_vlen = 64U;
  static constexpr auto max_vlen = 1U << 16;
  return (vlen >= min_vlen && vlen <= max_vlen && is_power_of_2(vlen));
}

#ifdef VLEN
constexpr unsigned vlen = VLEN;
#else
// Use default VLEN of 1024
constexpr unsigned vlen = 1024;
#endif

static_assert(is_legal_vlen(vlen), "Illegal VLEN!");

constexpr auto n_registers = 32;
constexpr auto n_csrs = 4096;
constexpr auto n_vector_registers = 32;
constexpr auto n_vector_field_bytes = (vlen >> 3) * n_vector_registers;

using RegisterFile = std::array<reg_t, n_registers>;
using FloatRegisterFile = std::array<freg_t, n_registers>;
using CSRFile = std::vector<reg_t>;
using VectorField = std::array<uint8_t, n_vector_field_bytes>;

class alignas(64) CPU {
public:
  bool exit = false;
  signed_reg_t exit_code = 0;
  reg_t pc = 0;
  uint64_t instruction_count = 0;
  RegisterFile registers{};
  FloatRegisterFile f_registers{};
  CSRFile csrs = CSRFile(n_csrs, 0);
  std::unordered_map<reg_t, size_t> pc_target_map;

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

  auto read_freg(unsigned const reg) -> float_flen_t {
    return float_flen_t{f_registers[reg]};
  }

  auto read_freg_f32(unsigned const reg) -> float32_t {
#ifdef RV64
    return f64_to_f32(float64_t{f_registers[reg]});
#else
    return float32_t{f_registers[reg]};
#endif
  }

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

  auto write_freg(unsigned const reg, float_flen_t const value) -> void {
    f_registers[reg] = value.v;
  }

  auto write_freg_f32(unsigned const reg, float32_t const value) -> void {
#ifdef RV64
    f_registers[reg] = f32_to_f64(value);
#else
    f_registers[reg] = value.v;
#endif
  }

  auto write_pc_abs(reg_t const value) -> void { pc = value; }

  auto write_pc_rel(reg_t const offset) -> void { pc += offset; }
};

// NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic,
// cppcoreguidelines-pro-bounds-constant-array-index,
// cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)