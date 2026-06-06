#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <decoder/riscv.hpp>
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
  uint64_t pc = 0;
  uint64_t instruction_count = 0;
  uint8_t *memory = nullptr;
  size_t memory_size = 0;
  RegisterFile registers{0};
  VectorField vector_field{0};
  CSRFile csrs{0};
  CPU(uint64_t entry, uint8_t *memory_in, size_t memory_size_in) {
    pc = entry;
    memory = memory_in;
    memory_size = memory_size_in;
  }
  CPU() = delete;
  inline constexpr auto read_reg(size_t reg) -> reg_t {
    // std::printf("R REG { 0x%x | %u | %i } <- x%lu\n", registers[reg],
    //             registers[reg], registers[reg], reg);
    return registers[reg];
  }
  inline constexpr auto write_reg(size_t reg, reg_t value) -> void {
    // std::printf("W REG { 0x%x | %u | %i } -> x%lu\n", value, value, value,
    // reg);
    registers[reg] = value;
  }

  inline constexpr auto read_pc() -> uint64_t {
    // std::printf("R PC 0x%lx\n", pc);
    return pc;
  }

  inline constexpr auto write_pc_abs(uint64_t value) -> void {
    pc = value;
    // std::printf("W ABS PC 0x%lx\n", pc);
  }

  inline constexpr auto write_pc_rel(uint64_t offset) -> void {
    pc += offset;
    // std::printf("W REL PC 0x%lx\n", pc);
  }

  inline auto read_mem(uint64_t const address, size_t const n_bytes,
                       bool const is_signed) -> reg_t {
    reg_t value = 0;
    std::memcpy(&value, memory + address, n_bytes);
    value = is_signed ? sign_extend(value, n_bytes << 3) : value;
    // std::printf("R MEM { %x | %u | %i } <- M[%lx]\n", value, value, value,
    //             address);
    return value;
  }

  inline auto write_mem(uint64_t const address, reg_t const value,
                        size_t const n_bytes) -> void {
    // std::printf("W MEM { %x | %u | %i } -> M[%lx]\n", value, value, value,
    //             address);
    std::memcpy(memory + address, &value, n_bytes);
  }
};