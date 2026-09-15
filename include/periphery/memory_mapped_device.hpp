/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the base class for emulating memory-mapped
 * devices.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>
#include <unistd.h>

inline constexpr auto mmio_low_address = 0x80000000;

class MemoryMappedDevice {
private:
  reg_t const base_address_;
  size_t const n_pages_;
  char const *name_;

public:
  auto get_base_address() -> reg_t { return base_address_; }
  auto get_n_pages() -> size_t { return n_pages_; }
  auto get_name() -> char const * { return name_; }

  MemoryMappedDevice() = delete;
  MemoryMappedDevice(reg_t const base_address, size_t const device_size,
                     char const *name)
      : base_address_(base_address),
        n_pages_((device_size + getpagesize() - 1) / getpagesize()),
        name_(name) {}

  virtual auto read(reg_t const offset, void *dest,
                    size_t const n_bytes) -> bool = 0;
  virtual auto write(reg_t const offset, void const *src,
                     size_t const n_bytes) -> bool = 0;
};