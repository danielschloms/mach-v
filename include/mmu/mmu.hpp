/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the API for the registration and usage memory
 * mapped devices.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <mmu/memory_mapped_device.hpp>

struct MemInfo {
  uint8_t *memory;
  size_t size;
};

inline constexpr auto mmio_low_address = 0x80000000;

/**
 * @brief Register a memory mapped device at an address range.
 * @param device A pointer to the memory mapped device object
 * @returns True if successful, false otherwise
 */
auto mmu_register_device(MemoryMappedDevice *device) -> bool;

auto get_memory_pointer() -> uint8_t *;
auto get_memory_size() -> size_t;

// We probably need C linkage to import these functions into a JIT context
extern "C" {
__attribute__((used)) auto __attribute__((used))
mmu_read(reg_t const address, void *dest, uint32_t const n_bytes) -> bool;

__attribute__((used)) auto __attribute__((used))
mmu_write(reg_t const address, void const *src, uint32_t const n_bytes) -> bool;
}