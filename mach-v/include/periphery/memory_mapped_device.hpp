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

class MemoryMappedDevice {
private:
  reg_t base_address_;
  size_t n_pages_;
  char const *name_;

public:
  MemoryMappedDevice(MemoryMappedDevice const &) = delete;
  MemoryMappedDevice(MemoryMappedDevice &&) = delete;
  auto operator=(MemoryMappedDevice const &) -> MemoryMappedDevice & = delete;
  auto operator=(MemoryMappedDevice &&) -> MemoryMappedDevice & = delete;
  virtual ~MemoryMappedDevice() = default;
  [[nodiscard]] auto get_base_address() const -> reg_t { return base_address_; }
  [[nodiscard]] auto get_n_pages() const -> size_t { return n_pages_; }
  [[nodiscard]] auto get_name() const -> char const * { return name_; }

  MemoryMappedDevice() = delete;
  MemoryMappedDevice(reg_t const base_address, size_t const device_size,
                     char const *name)
      : base_address_(base_address),
        n_pages_((device_size + getpagesize() - 1) / getpagesize()),
        name_(name) {}

  virtual auto read(reg_t offset, void *dest, size_t n_bytes) -> bool = 0;
  virtual auto write(reg_t offset, void const *src, size_t n_bytes) -> bool = 0;
};