/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements a basic MMU.
 */

#include <algorithm>
#include <architecture/riscv.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <elfio/elfio_dump.hpp>
#include <elfloader/elfloader.hpp>
#include <mmu/memory_mapped_device.hpp>
#include <mmu/mmu.hpp>
#include <optional>
#include <unistd.h>
#include <unordered_map>
#include <utility/utility.hpp>

namespace MMU {

// --- Private constants & structs ---

struct SegmentInfo {
  unsigned size_to_end;
  AccessFlags flags;
};

constexpr auto rom_start = 0x0;
constexpr auto rom_size = 0x100000;
constexpr auto ram_start = rom_start + rom_size;
constexpr auto ram_size = 0x100000;
constexpr auto memory_size = ram_start + ram_size;
auto const page_size = static_cast<unsigned>(getpagesize());
auto const page_mask = page_size - 1;

// --- Private globals ---

auto mmio_device_map = std::unordered_map<reg_t, MemoryMappedDevice *>{};
auto memory_region_map = std::unordered_map<reg_t, SegmentInfo>{};
auto main_memory = std::array<uint8_t, memory_size>{0};

// --- Private function declarations ---

auto check_memory_access(reg_t const address, AccessFlags const required_flags,
                         unsigned required_bytes) -> bool;

// --- Public function definitions ---

auto init() -> void {
  register_memory_region(rom_start, rom_size, x_access_flag | r_access_flag);
  register_memory_region(ram_start, ram_size, w_access_flag | r_access_flag);
}

auto get_memory_pointer() -> uint8_t * { return main_memory.data(); }

auto get_memory_size() -> size_t { return main_memory.size(); }

auto register_device(MemoryMappedDevice *device) -> bool {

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

  auto const device_pages = device->get_n_pages();
  std::printf("[MMU] Register memory mapped device '%s' at 0x%08x - 0x%08lx\n",
              device->get_name(), base_address,
              base_address + (device_pages * page_size));
  for (size_t page = 0; page < device->get_n_pages(); ++page) {
    auto const address = base_address + page * page_size;
    if (mmio_device_map.contains(address)) {
      std::printf("[MMU] Warning, another device '%s' is already "
                  "registered at address 0x%lx, skipping device\n",
                  mmio_device_map[address]->get_name(),
                  static_cast<uint64_t>(address));

      // Unregister device from previously assigned addresses
      for (size_t unreg_page = 0; unreg_page < page; ++unreg_page) {
        auto const unreg_address = base_address + unreg_page * page_size;
        mmio_device_map.erase(unreg_address);
      }
      return false;
    }
    mmio_device_map[address] = device;
  }

  return true;
}

auto register_memory_region(reg_t const base_address, unsigned const size,
                            AccessFlags const access_flags) -> bool {

  if (size % page_size != 0) {
    std::printf("[MMU] Error, memory region size must be a multiple of 0x%x",
                page_size);
    std::exit(EXIT_FAILURE);
  }
  if (base_address % page_size != 0) {
    std::printf("[MMU] Error, memory region aligned to 0x%x", page_size);
    std::exit(EXIT_FAILURE);
  }
  auto const n_pages = (size + page_size - 1) / page_size;
  std::printf("[MMU] Register 0x%08x - 0x%08x with access flags %s\n",
              base_address, base_address + size,
              ELFIO::dump::str_segment_flag(access_flags).c_str());
  for (unsigned page = 0; page < n_pages; ++page) {
    auto const address = base_address + (page * page_size);
    if (memory_region_map.contains(address)) {
      std::printf(
          "[MMU] Error, another memory region is already registered at 0x%08lx",
          static_cast<uint64_t>(address));
      std::exit(EXIT_FAILURE);
    }
    memory_region_map[address] = SegmentInfo{
        .size_to_end = (base_address + size) - address, .flags = access_flags};
  }
  return true;
}

auto load(reg_t const address, void const *src, size_t const n_bytes,
          AccessFlags access_flags) -> bool {
  auto const it = memory_region_map.find(address);
  if (it == memory_region_map.end()) {
    std::printf("[MMU] Error, cannot load at 0x%08x, no segment found\n",
                address);
    std::exit(EXIT_FAILURE);
  }
  auto const memory_region_access_flags = it->second.flags;
  bool const has_access =
      (memory_region_access_flags & access_flags) == access_flags;
  if (!has_access) {
    std::printf(
        "[MMU] Error, cannot load %s segment in %s memory region\n",
        ELFIO::dump::str_segment_flag(access_flags).c_str(),
        ELFIO::dump::str_segment_flag(memory_region_access_flags).c_str());
    std::exit(EXIT_FAILURE);
  }
  bool const in_range = n_bytes <= it->second.size_to_end;
  if (!in_range) {
    std::printf(
        "[MMU] Error, cannot load segment from 0x%08x - 0x%08lx, memory "
        "region ends at 0x%08x\n",
        address, address + n_bytes, address + it->second.size_to_end);
    std::exit(EXIT_FAILURE);
  }
  std::memcpy(main_memory.data() + address, src, n_bytes);
  return true;
}

auto fetch(reg_t const pc) -> std::optional<Instruction> {
  if (!check_memory_access(pc, x_access_flag, 4)) {
    std::printf("[MMU] Warning, instruction access fault\n");
    return {};
  }
  return *(reinterpret_cast<Instruction *>(main_memory.data() + pc));
}

extern "C" {

auto mmu_read(reg_t const address, void *dest, uint32_t const n_bytes) -> bool {
  if (!(address & mmio_low_address)) {
    // Regular memory access
    if (!check_memory_access(address, r_access_flag, n_bytes)) {
      std::printf("[MMU] Warning, (memory) load access fault @ 0x%lx\n",
                  static_cast<uint64_t>(address));
      return false;
    }
#ifdef PRINT_RW
    reg_t val = 0;
    std::memcpy(&val, main_memory.data() + address, n_bytes);
    std::printf("Read M[0x%lx] -> [ 0x%lx | %lu | %li ]\n",
                static_cast<uint64_t>(address), static_cast<uint64_t>(val),
                static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    std::memcpy(dest, main_memory.data() + address, n_bytes);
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
  if (!(address & mmio_low_address)) {
    // Regular memory access
    if (!check_memory_access(address, r_access_flag, n_bytes)) {
      std::printf("[MMU] Warning, (memory) load access fault @ 0x%lx\n",
                  static_cast<uint64_t>(address));
      return false;
    }
#ifdef PRINT_RW
    reg_t val = 0;
    std::memcpy(&val, main_memory.data() + address, n_bytes);
    std::printf("Read M[0x%lx] -> [ 0x%lx | %lu | %li ]\n",
                static_cast<uint64_t>(address), static_cast<uint64_t>(val),
                static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    *dest = 0;
    std::memcpy(dest, main_memory.data() + address, n_bytes);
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
  if (!(address & mmio_low_address)) {
    // Regular memory access
    if (!check_memory_access(address, w_access_flag, n_bytes)) {
      std::printf("[MMU] Warning, (memory) store access fault @ 0x%lx\n",
                  static_cast<uint64_t>(address));
      return false;
    }
#ifdef PRINT_RW
    reg_t val = 0;
    std::memcpy(&val, src, n_bytes);
    std::printf("Write M[0x%lx] <- [ 0x%lx | %lu | %li ]\n",
                static_cast<uint64_t>(address), static_cast<uint64_t>(val),
                static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    std::memcpy(main_memory.data() + address, src, n_bytes);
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
} // extern "C"

// --- Private function definitions ---

auto check_memory_access(reg_t const address, AccessFlags const required_flags,
                         unsigned required_bytes) -> bool {
  // TODO: What about reads that cross memory region boundaries?
  auto const offset = address & page_mask;
  auto const base_address = address & ~page_mask;
  auto const it = memory_region_map.find(base_address);
  [[unlikely]] if (it == memory_region_map.end()) {
    std::printf("[MMU] No segment at 0x%08x\n", base_address);
    return false;
  }
  bool const has_access = (it->second.flags & required_flags) == required_flags;
  bool const in_range = offset + required_bytes <= it->second.size_to_end;
  return has_access && in_range;
}

} // namespace MMU