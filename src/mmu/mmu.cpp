/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the registration and usage of memory mapped
 * devices.
 */

#include <architecture/riscv.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mmu/memory_mapped_device.hpp>
#include <mmu/mmu.hpp>
#include <unistd.h>
#include <unordered_map>
#include <utility/utility.hpp>

namespace MMU {

// --- Private constants ---

constexpr auto memory_size = 0x400000;
auto const page_mask = getpagesize() - 1;

// --- Private globals ---

auto mmio_device_map = std::unordered_map<reg_t, MemoryMappedDevice *>{};
auto mmu_memory = std::array<uint8_t, memory_size>{0};

// --- Public function definitions ---

auto fetch(reg_t pc) -> Instruction {
  return *(reinterpret_cast<Instruction *>(mmu_memory.data() + pc));
}

auto get_memory_pointer() -> uint8_t * { return mmu_memory.data(); }

auto get_memory_size() -> size_t { return mmu_memory.size(); }

auto mmu_register_device(MemoryMappedDevice *device) -> bool {

  auto const base_address = device->get_base_address();

  if (base_address < mmio_low_address) {
    std::printf("[MMU] Warning, base address of device '%s' "
                "((0x%lx)) "
                "is below MMIO region (0x%lx), skipping device\n",
                device->get_name(), static_cast<uint64_t>(base_address),
                static_cast<uint64_t>(mmio_low_address));
    return false;
  }

  if (base_address & page_mask) {
    std::printf("[MMU] Warning, base address of device '%s' "
                "is not page-aligned, skipping device\n",
                device->get_name());
    return false;
  }

  for (size_t page = 0; page < device->get_n_pages(); ++page) {
    auto const address = base_address + page * getpagesize();
    if (mmio_device_map.contains(address)) {
      std::printf("[MMU] Warning, another device '%s' is already "
                  "registered at address 0x%lx, skipping device\n",
                  mmio_device_map[address]->get_name(),
                  static_cast<uint64_t>(address));

      // Unregister device from previously assigned addresses
      for (size_t unreg_page = 0; unreg_page < page; ++unreg_page) {
        auto const unreg_address = base_address + unreg_page * getpagesize();
        mmio_device_map.erase(unreg_address);
      }
      return false;
    }
    mmio_device_map[address] = device;
  }

  return true;
}

extern "C" {

auto mmu_read(reg_t const address, void *dest, uint32_t const n_bytes) -> bool {
  [[likely]] if (!(address & mmio_low_address)) {
    // Regular memory access
    // TODO: also check against memory segment access rights
    if (address + n_bytes > mmio_low_address) {
      std::printf("[MMU] Warning, (memory) load access fault\n");
      return false;
    }
#ifdef PRINT_RW
    reg_t val = 0;
    std::memcpy(&val, mmu_memory.data() + address, n_bytes);
    std::printf("Read M[0x%lx] -> [ 0x%lx | %lu | %li ]\n",
                static_cast<uint64_t>(address), static_cast<uint64_t>(val),
                static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    std::memcpy(dest, mmu_memory.data() + address, n_bytes);
    return true;
  } else {
    // MMIO
    auto const base_address = address & ~page_mask;
    auto const it = mmio_device_map.find(base_address);
    if (it == mmio_device_map.end()) {
      std::printf("[MMU] Warning, (MMIO) load access fault\n");
      return false;
    }
    auto *const device = it->second;
    return device->read(address & page_mask, dest, n_bytes);
  }
}

auto mmu_read_to_reg(reg_t const address, reg_t *dest, uint32_t const n_bytes,
                  bool const is_signed) -> bool {
  [[likely]] if (!(address & mmio_low_address)) {
    // Regular memory access
    // TODO: also check against memory segment access rights
    if (address + n_bytes > mmio_low_address) {
      std::printf("[MMU] Warning, (memory) load access fault\n");
      return false;
    }
#ifdef PRINT_RW
    reg_t val = 0;
    std::memcpy(&val, mmu_memory.data() + address, n_bytes);
    std::printf("Read M[0x%lx] -> [ 0x%lx | %lu | %li ]\n",
                static_cast<uint64_t>(address), static_cast<uint64_t>(val),
                static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    std::memcpy(dest, mmu_memory.data() + address, n_bytes);
    if (is_signed) {
      *dest = sign_extend(*dest, n_bytes << 3);
    }
    return true;
  } else {
    // MMIO
    auto const base_address = address & ~page_mask;
    auto const it = mmio_device_map.find(base_address);
    if (it == mmio_device_map.end()) {
      std::printf("[MMU] Warning, (MMIO) load access fault\n");
      return false;
    }
    auto *const device = it->second;
    return device->read(address & page_mask, dest, n_bytes);
  }
}

auto mmu_write(reg_t const address, void const *src,
               uint32_t const n_bytes) -> bool {
  [[likely]] if (!(address & mmio_low_address)) {
    // Regular memory access
    // TODO: also check against memory segment access rights
    if (address + n_bytes > mmio_low_address) {
      std::printf("[MMU] Warning, (memory) store access fault\n");
      return false;
    }
#ifdef PRINT_RW
    reg_t val = 0;
    std::memcpy(&val, src, n_bytes);
    std::printf("Write M[0x%lx] <- [ 0x%lx | %lu | %li ]\n",
                static_cast<uint64_t>(address), static_cast<uint64_t>(val),
                static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    std::memcpy(mmu_memory.data() + address, src, n_bytes);
    return true;
  } else {
    auto const base_address = address & ~page_mask;
    auto const it = mmio_device_map.find(base_address);
    if (it == mmio_device_map.end()) {
      std::printf("[MMU] Warning, (MMIO) store access fault\n");
      return false;
    }
    auto *const device = it->second;
    return device->write(address & page_mask, src, n_bytes);
  }
}
}

} // namespace MMU