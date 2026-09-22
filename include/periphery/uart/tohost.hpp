/**
 * @file
 * @author Daniel Schloms
 * @brief Memory mapped device for communication with common test that
 * write to a special 'tohost' address to immediately terminate.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mmu/memory_mapped_device.hpp>

class ToHost : public MemoryMappedDevice {
private:
public:
  ToHost(reg_t const base_address, const char *name)
      : MemoryMappedDevice(base_address, 8, name) {}

  auto read(reg_t const offset, void *dest, size_t const n_bytes)
      -> bool override {
    std::printf("[ToHost] Warning, ToHost only supports write\n");
    (void)offset;
    (void)dest;
    (void)n_bytes;
    return false;
  }

  auto write(reg_t const offset, void const *src, size_t const n_bytes)
      -> bool override {
    if (n_bytes > sizeof(signed_reg_t)) {
      std::printf("[ToHost] Warning, ToHost only supports writes up to %lu "
                  "bytes, ignoring everything beyond\n",
                  sizeof(signed_reg_t));
    }
    (void)offset;
    signed_reg_t value = 0;
    std::memcpy(&value, src, n_bytes);
    std::printf("[ToHost] Writing to host, code %li",
                static_cast<int64_t>(value));
    // Since 1 is the success value, exit with value - 1
    std::exit(value - 1);
  }
};