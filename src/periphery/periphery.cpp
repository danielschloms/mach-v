/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the registration and usage of memory mapped
 * devices.
 */

#include <architecture/riscv.hpp>
#include <cstdio>
#include <cstdlib>
#include <periphery/memory_mapped_device.hpp>
#include <periphery/uart/uart.hpp>
#include <unordered_map>

auto memory_mapped_map = std::unordered_map<reg_t, MemoryMappedDevice *>{};

/**
 * @brief Register a memory mapped device at an address range.
 * @param device A pointer to the memory mapped device object
 * @param low_addr The lower bound of the address range
 * @param high_addr The upper bound of the address range
 * @returns True if successful, false otherwise
 */
auto register_device(MemoryMappedDevice *device, reg_t const low_addr,
                     reg_t const high_addr) -> bool {

  if (low_addr > high_addr) {
    // TODO: better logging with warnings/errors/etc.
    std::printf("[Memory Mapped Devices] Warning, low address (0x%lx) higher "
                "than high address (0x%lx), skipping device.\n",
                static_cast<uint64_t>(low_addr),
                static_cast<uint64_t>(high_addr));
    return false;
  }

  for (reg_t addr = low_addr; addr <= high_addr; ++addr) {
    if (memory_mapped_map.contains(addr)) {
      std::printf("[Memory Mapped Devices] Error, another device is already "
                  "registered at address 0x%lx\n",
                  static_cast<uint64_t>(addr));
      std::exit(EXIT_FAILURE);
    }

    memory_mapped_map[addr] = device;
  }

  return true;
}