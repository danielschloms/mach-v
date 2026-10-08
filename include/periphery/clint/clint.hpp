#pragma once

#include <cstdint>
#include <periphery/interrupt_device.hpp>
#include <periphery/memory_mapped_device.hpp>

class Clint : public MemoryMappedDevice, public InterruptDevice {
private:
  uint32_t period_ms_ = 1000;

public:
  Clint(reg_t const base_address, char const *name)
      : MemoryMappedDevice(base_address, 0x1000, name) {}

  virtual auto read(reg_t const offset, void *dest, size_t const n_bytes)
      -> bool {
    return false;
  }

  virtual auto write(reg_t const offset, void const *src, size_t const n_bytes)
      -> bool {
    switch (offset) {
    default:
      return false;
    }
  }
};