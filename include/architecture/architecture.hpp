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
  bool sh_attention =
      false; //< Set true if first instruction in SH sequence is registered
  signed_reg_t exit_code = 0;
  reg_t pc = 0;
  uint64_t instruction_count = 0;
  // uint8_t *memory = nullptr;
  // size_t memory_size = 0;
  RegisterFile registers{0};
  VectorField vector_field{0};
  CSRFile csrs{0};
  std::string writes = "";
  std::string reads = "";
  std::string asm_string = "";
  std::unordered_map<reg_t, size_t> pc_target_map{};

  CPU(reg_t entry/*, uint8_t *memory_in, size_t memory_size_in*/) {
    pc = entry;
    // memory = memory_in;
    // memory_size = memory_size_in;
  }
  CPU() = delete;

  auto fetch(reg_t fetch_pc) -> Instruction {
    // TODO: proper memory (segments, illegal address, ...)
    Instruction instruction = 0;
    // std::memcpy(&instruction, memory + fetch_pc, sizeof(Instruction));
    mmu_read(fetch_pc, &instruction, 4);
    return instruction;
  }

  auto read_reg(size_t reg) -> reg_t {
#ifdef PRINT_RW
    if (reg != zero) {
      reads += std::format("Read x{} -> [ 0x{:x} | {} | {} ]\n", reg,
                           registers[reg], registers[reg],
                           static_cast<signed_reg_t>(registers[reg]));
    }
#endif
    return registers[reg];
  }

  auto write_reg(size_t reg, reg_t value) -> void {
#ifdef PRINT_RW
    if (reg != zero) {
      writes += std::format("Write x{} <- [ 0x{:x} | {} | {} ]\n", reg, value,
                            value, static_cast<signed_reg_t>(value));
    }
#endif
    registers[reg] = value;
  }

  auto read_pc() -> reg_t {
#ifdef PRINT_RW
    // reads += std::format("Read PC -> 0x{:x}\n", pc);
#endif
    return pc;
  }

  auto write_pc_abs(reg_t value) -> void {
#ifdef PRINT_RW
    // writes += std::format("Write PC abs <- 0x{:x}\n", value);
#endif
    pc = value;
  }

  auto write_pc_rel(reg_t offset) -> void {
#ifdef PRINT_RW
    // writes += std::format("Write PC rel <- 0x{:x} (0x{:x} + 0x{:x})\n",
    //                       pc + offset, pc,
    //                       static_cast<signed_reg_t>(offset));
#endif
    pc += offset;
  }

  auto read_mem(reg_t const address, size_t const n_bytes,
                bool const is_signed) -> reg_t {
    reg_t value = 0;
    // std::memcpy(&value, memory + address, n_bytes);
    mmu_read(address, &value, n_bytes);
    value = is_signed ? sign_extend(value, n_bytes << 3) : value;
#ifdef PRINT_RW
    reads += std::format("Read M[0x{:x}] -> [ 0x{:x} | {} | {} ]\n", address,
                         value, value, static_cast<signed_reg_t>(value));
#endif
    return value;
  }

  auto write_mem(reg_t const address, reg_t const value,
                 size_t const n_bytes) -> void {
#ifdef PRINT_RW
    writes += std::format("Write M[0x{:x}] <- [ 0x{:x} | {} | {} ]\n", address,
                          value, value, static_cast<signed_reg_t>(value));
#endif
    // std::memcpy(memory + address, &value, n_bytes);
    mmu_write(address, &value, n_bytes);
  }

  auto print_trace() -> void {
#ifdef PRINT_ASM
    std::printf("%s%s%s", reads.c_str(), asm_string.c_str(), writes.c_str());
#endif
    reads = "";
    writes = "";
    asm_string = "";
  }
};