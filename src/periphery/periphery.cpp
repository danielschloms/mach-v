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
#include <unistd.h>
#include <unordered_map>
#include <utility/utility.hpp>

// --- Private globals ---

auto memory_mapped_map = std::unordered_map<reg_t, MemoryMappedDevice *>{};
auto const page_mask = getpagesize() - 1;

// --- Public function definitions ---

/**
 * @brief Register a memory mapped device at an address range.
 * @param device A pointer to the memory mapped device object
 * @returns True if successful, false otherwise
 */
auto register_device(MemoryMappedDevice *device) -> bool {

  auto const base_address = device->get_base_address();

  if (base_address < mmio_low_address) {
    std::printf("[Memory Mapped Devices] Warning, base address of device '%s' "
                "((0x%lx)) "
                "is below MMIO region (0x%lx), skipping device\n",
                device->get_name(), static_cast<uint64_t>(base_address),
                static_cast<uint64_t>(mmio_low_address));
    return false;
  }

  if (base_address & page_mask) {
    std::printf("[Memory Mapped Devices] Warning, base address of device '%s' "
                "is not page-aligned, skipping device\n",
                device->get_name());
    return false;
  }

  for (size_t page = 0; page < device->get_n_pages(); ++page) {
    auto const address = base_address + page * getpagesize();
    if (memory_mapped_map.contains(address)) {
      std::printf(
          "[Memory Mapped Devices] Warning, another device '%s' is already "
          "registered at address 0x%lx, skipping device\n",
          memory_mapped_map[address]->get_name(),
          static_cast<uint64_t>(address));

      // Unregister device from previously assigned addresses
      for (size_t unreg_page = 0; unreg_page < page; ++unreg_page) {
        auto const unreg_address = base_address + unreg_page * getpagesize();
        memory_mapped_map.erase(unreg_address);
      }
      return false;
    }
    memory_mapped_map[address] = device;
  }

  return true;
}

auto read_memory_mapped_address(reg_t const address, void *dest,
                                size_t const n_bytes) -> bool {
  auto const base_address = address & ~page_mask;
  auto const it = memory_mapped_map.find(base_address);
  if (it == memory_mapped_map.end()) {
    return false;
  }
  auto *const device = it->second;
  return device->read(address & page_mask, dest, n_bytes);
}

auto write_memory_mapped_address(reg_t const address, void const *src,
                                 size_t const n_bytes) -> bool {
  auto const base_address = address & ~page_mask;
  auto const it = memory_mapped_map.find(base_address);
  if (it == memory_mapped_map.end()) {
    return false;
  }
  auto *const device = it->second;
  return device->write(address & page_mask, src, n_bytes);
}