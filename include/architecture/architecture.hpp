#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <decoder/riscv.hpp>
#include <format>
#include <ostream>
#include <sstream>
#include <string>
#include <utility/utility.hpp>
#include <vector>

constexpr auto is_legal_vlen(unsigned vlen) {
  static constexpr auto min_vlen = 64U;
  static constexpr auto max_vlen = 1U << 16;
  auto const is_power_of_2 = (vlen & (vlen - 1)) == 0;
  return (vlen >= min_vlen && vlen <= max_vlen && is_power_of_2);
}

#ifdef VLEN
static constexpr auto vlen = VLEN;
#else
// Use default VLEN of 1024
static constexpr auto vlen = 1024;
#endif

static_assert(is_legal_vlen(vlen), "Illegal VLEN!");

using RVRegister = uint32_t;
using RegisterFile = std::array<RVRegister, 32>;
using CSRFile = std::array<RVRegister, 4096>;
using VectorField = std::array<uint8_t, (vlen >> 3) * 32>;

struct CPU {
  reg_t pc = 0;
  uint64_t instruction_count = 0;
  uint8_t *memory = nullptr;
  size_t memory_size = 0;
  RegisterFile registers{0};
  VectorField vector_field{0};
  std::string writes = "";
  std::string reads = "";
  std::string asm_string = "";
  CSRFile csrs{0};
  CPU(reg_t entry, uint8_t *memory_in, size_t memory_size_in) {
    pc = entry;
    memory = memory_in;
    memory_size = memory_size_in;
  }
  CPU() = delete;
  inline constexpr auto read_reg(size_t reg) -> reg_t {
#ifdef PRINT_RW
    reads +=
        std::format("Read x{} -> [ 0x{:x} | {} | {} ]\n", reg, registers[reg],
                    registers[reg], static_cast<signed_reg_t>(registers[reg]));
#endif
    return registers[reg];
  }
  inline constexpr auto write_reg(size_t reg, reg_t value) -> void {
#ifdef PRINT_RW
    writes += std::format("Write x{} <- [ 0x{:x} | {} | {} ]\n", reg, value,
                          value, static_cast<signed_reg_t>(value));
#endif
    registers[reg] = value;
  }

  inline constexpr auto read_pc() -> reg_t {
#ifdef PRINT_RW
    reads += std::format("Read PC -> 0x{:x}\n", pc);
#endif
    return pc;
  }

  inline constexpr auto write_pc_abs(reg_t value) -> void {
#ifdef PRINT_RW
    writes += std::format("Write PC abs <- 0x{:x}\n", value);
#endif
    pc = value;
  }

  inline constexpr auto write_pc_rel(reg_t offset) -> void {
#ifdef PRINT_RW
    writes += std::format("Write PC rel <- 0x{:x} (0x{:x} + 0x{:x})\n",
                          pc + offset, pc, static_cast<signed_reg_t>(offset));
#endif
    pc += offset;
  }

  inline auto read_mem(uint64_t const address, size_t const n_bytes,
                       bool const is_signed) -> reg_t {
    reg_t value = 0;
    std::memcpy(&value, memory + address, n_bytes);
    value = is_signed ? sign_extend(value, n_bytes << 3) : value;
#ifdef PRINT_RW
    reads += std::format("Read M[0x{:x}] -> [ 0x{:x} | {} | {} ]\n", address,
                         value, value, static_cast<signed_reg_t>(value));
#endif
    return value;
  }

  inline auto write_mem(uint64_t const address, reg_t const value,
                        size_t const n_bytes) -> void {
#ifdef PRINT_RW
    reads += std::format("Write M[0x{:x}] <- [ 0x{:x} | {} | {} ]\n", address,
                         value, value, static_cast<signed_reg_t>(value));
#endif
    std::memcpy(memory + address, &value, n_bytes);
  }

  auto print_trace() -> void {
    std::printf("%s%s%s----------\n", reads.c_str(), asm_string.c_str(),
                writes.c_str());
    reads = "";
    writes = "";
    asm_string = "";
  }
};