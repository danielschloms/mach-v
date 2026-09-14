/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the registration and usage of memory mapped
 * devices.
 */

#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <periphery/memory_mapped_device.hpp>
#include <unordered_map>

// --- Private globals ---

auto memory_mapped_map = std::unordered_map<reg_t, MemoryMappedDevice *>{};

// --- Public function definitions ---

/**
 * @brief Register a memory mapped device at an address range.
 * @param device A pointer to the memory mapped device object
 * @returns True if successful, false otherwise
 */
auto register_device(MemoryMappedDevice *device) -> bool {

  // TODO: use page-aligned addresses
  auto const base_addr = device->get_base_address();
  auto const addr_width = device->get_n_pages();
  for (auto addr = base_addr; addr < base_addr + addr_width; ++addr) {
    if (memory_mapped_map.contains(addr)) {
      std::printf("[Memory Mapped Devices] Warning, device '%s' is already "
                  "registered at address 0x%lx\n",
                  memory_mapped_map[addr]->get_name(),
                  static_cast<uint64_t>(addr));

      for (auto unreg_addr = base_addr; unreg_addr < addr; ++unreg_addr) {
        memory_mapped_map.erase(unreg_addr);
      }
      return false;
    }
    memory_mapped_map[addr] = device;
  }

  return true;
}

auto read_memory_mapped_address(reg_t const address, void *dest,
                                size_t const n_bytes) -> bool {
  auto const it = memory_mapped_map.find(address);
  if (it == memory_mapped_map.end()) {
    return false;
  }
  auto *const device = it->second;
  return device->read(address - device->get_base_address(), dest, n_bytes);
}

auto write_memory_mapped_address(reg_t const address, void const *src,
                                 size_t const n_bytes) -> bool {
  auto const it = memory_mapped_map.find(address);
  if (it == memory_mapped_map.end()) {
    return false;
  }
  auto *const device = it->second;
  return device->write(address - device->get_base_address(), src, n_bytes);
}