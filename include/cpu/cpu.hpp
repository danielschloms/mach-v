/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the CPU class.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <mmu/mmu.hpp>
#include <string>
#include <unordered_map>
#include <utility/utility.hpp>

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
using CSRFile = std::array<reg_t, n_csrs>;
using VectorField = std::array<uint8_t, n_vector_field_bytes>;

class CPU {
public:
  bool exit = false;
  bool interrupt_pending = false;
  signed_reg_t exit_code = 0;
  reg_t pc = 0;
  uint64_t instruction_count = 0;
  RegisterFile registers{0};
  VectorField vector_field{0};
  CSRFile csrs{0};
  std::unordered_map<reg_t, size_t> pc_target_map{};

  CPU(reg_t const entry) : pc(entry) {}
  CPU() = delete;

  auto reg_ptr(unsigned reg) -> reg_t * { return registers.data() + reg; }

  auto read_reg(unsigned reg) -> reg_t { return registers[reg]; }

  auto read_reg_signed(unsigned reg) -> signed_reg_t {
    return static_cast<signed_reg_t>(registers[reg]);
  }

  auto write_reg(size_t reg, reg_t value) -> void { registers[reg] = value; }

  auto read_pc() -> reg_t { return pc; }

  auto write_pc_abs(reg_t value) -> void { pc = value; }

  auto write_pc_rel(reg_t offset) -> void { pc += offset; }
};

// class CPU {
// public:
//   bool exit = false;
//   signed_reg_t exit_code = 0;
//   reg_t pc = 0;
//   uint64_t instruction_count = 0;
//   RegisterFile registers{0};
//   VectorField vector_field{0};
//   CSRFile csrs{0};
//   std::string writes = "";
//   std::string reads = "";
//   std::string asm_string = "";
//   std::unordered_map<reg_t, size_t> pc_target_map{};

//   CPU(reg_t const entry) : pc(entry) {}
//   CPU() = delete;

//   auto reg_ptr(unsigned reg) -> reg_t * { return registers.data() + reg; }

//   auto read_reg(unsigned reg) -> reg_t {
// #ifdef PRINT_RW
//     if (reg != zero) {
//       reads += std::format("Read {} -> [ 0x{:x} | {} | {} ]\n",
//                            abi_name_table[reg], registers[reg],
//                            registers[reg],
//                            static_cast<signed_reg_t>(registers[reg]));
//     }
// #endif
//     return registers[reg];
//   }

//   auto read_reg_signed(unsigned reg) -> signed_reg_t {
// #ifdef PRINT_RW
//     if (reg != zero) {
//       reads += std::format("Read {} -> [ 0x{:x} | {} | {} ]\n",
//                            abi_name_table[reg], registers[reg],
//                            registers[reg],
//                            static_cast<signed_reg_t>(registers[reg]));
//     }
// #endif
//     return static_cast<signed_reg_t>(registers[reg]);
//   }

//   auto write_reg(size_t reg, reg_t value) -> void {
// #ifdef PRINT_RW
//     if (reg != zero) {
//       writes +=
//           std::format("Write {} <- [ 0x{:x} | {} | {} ]\n",
//           abi_name_table[reg],
//                       value, value, static_cast<signed_reg_t>(value));
//     }
// #endif
//     registers[reg] = value;
//   }

//   auto read_pc() -> reg_t {
// #ifdef PRINT_RW
//     // reads += std::format("Read PC -> 0x{:x}\n", pc);
// #endif
//     return pc;
//   }

//   auto write_pc_abs(reg_t value) -> void {
// #ifdef PRINT_RW
//     // writes += std::format("Write PC abs <- 0x{:x}\n", value);
// #endif
//     pc = value;
//   }

//   auto write_pc_rel(reg_t offset) -> void {
// #ifdef PRINT_RW
//     // writes += std::format("Write PC rel <- 0x{:x} (0x{:x} + 0x{:x})\n",
//     //                       pc + offset, pc,
//     //                       static_cast<signed_reg_t>(offset));
// #endif
//     pc += offset;
//   }

//   auto print_trace() -> void {
// #ifdef PRINT_ASM
//     std::printf("%s%s%s", reads.c_str(), asm_string.c_str(), writes.c_str());
// #endif
//     reads = "";
//     writes = "";
//     asm_string = "";
//   }
// };