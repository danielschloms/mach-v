/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the base class for emulating memory-mapped
 * devices.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>

class MemoryMappedDevice {
private:
  reg_t base_address_;

public:
  auto get_base_address() -> reg_t { return base_address_; }

  MemoryMappedDevice() = delete;
  MemoryMappedDevice(reg_t const base_address) : base_address_(base_address) {}

  virtual auto read(reg_t const offset, size_t const n_bytes) -> void = 0;
  virtual auto write(reg_t const offset, size_t const n_bytes) -> void = 0;
};