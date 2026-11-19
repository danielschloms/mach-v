/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements a basic MMU.
 */

#include <algorithm>
#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <elfio/elfio_dump.hpp>
#include <elfloader/elfloader.hpp>
#include <mmu/mmu.hpp>
#include <periphery/memory_mapped_device.hpp>
#include <unistd.h>
#include <unordered_map>
#include <utility/utility.hpp>
#include <vector>

namespace MMU {

#ifdef VERBOSE
#define CPRINTF(...) std::printf(__VA_ARGS__)
#else
#define CPRINTF(...)
#endif

// --- Private constants & structs ---

struct SegmentInfo {
  reg_t base_address;
  unsigned size;
  AccessFlags flags;
};

constexpr auto rom_start = 0x0;
constexpr auto rom_size = 0x00100000;
constexpr auto ram_start = rom_start + rom_size;
constexpr auto ram_size = 0x00100000;
constexpr auto memory_size = ram_start + ram_size;
auto const page_size = static_cast<unsigned>(getpagesize());
auto const page_mask = page_size - 1;

// --- Private globals ---

namespace {
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
auto mmio_device_map = std::unordered_map<reg_t, MemoryMappedDevice *>{};
auto memory_regions = std::vector<SegmentInfo>{};
// Cache of the last matched memory region index, to speed up the (very hot)
// access-check fast path. Invalidated whenever a region is registered.
auto cached_region_index = static_cast<size_t>(-1);
auto cached_code_valid = false;
auto main_memory = std::array<uint8_t, memory_size>{0};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
} // namespace

// --- Private function declarations ---

auto check_memory_access(reg_t address, AccessFlags required_flags,
                         unsigned required_bytes) -> bool;

auto check_x_access(reg_t address) -> bool;

auto check_r_access(reg_t address, reg_t n_bytes) -> bool;

auto check_w_access(reg_t address, reg_t n_bytes) -> bool;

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
    CPRINTF("[MMU] Warning, base address of device '%s' "
            "((0x%lx)) "
            "is below MMIO region (0x%lx), skipping device\n",
            device->get_name(), static_cast<uint64_t>(base_address),
            static_cast<uint64_t>(mmio_low_address));
    return false;
  }

  if ((base_address & page_mask) != 0U) {
    CPRINTF("[MMU] Warning, base address of device '%s' "
            "is not page-aligned, skipping device\n",
            device->get_name());
    return false;
  }

  CPRINTF("[MMU] Register memory mapped device '%s' at 0x%08x - 0x%08lx\n",
          device->get_name(), base_address,
          base_address + (device->get_n_pages() * page_size));
  for (size_t page = 0; page < device->get_n_pages(); ++page) {
    auto const address = base_address + (page * page_size);
    if (mmio_device_map.contains(address)) {
      CPRINTF("[MMU] Warning, another device '%s' is already "
              "registered at address 0x%lx, skipping device\n",
              mmio_device_map[address]->get_name(),
              static_cast<uint64_t>(address));

      // Unregister device from previously assigned addresses
      for (size_t unreg_page = 0; unreg_page < page; ++unreg_page) {
        auto const unreg_address = base_address + (unreg_page * page_size);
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
    CPRINTF("[MMU] Error, memory region size must be a multiple of 0x%x",
            page_size);
    std::exit(EXIT_FAILURE);
  }
  if (base_address % page_size != 0) {
    CPRINTF("[MMU] Error, memory region aligned to 0x%x", page_size);
    std::exit(EXIT_FAILURE);
  }
  // Reject overlapping regions.
  auto const new_end = base_address + size;
  for (auto const &seg : memory_regions) {
    auto const old_end = seg.base_address + seg.size;
    if (base_address < old_end && new_end > seg.base_address) {
      CPRINTF("[MMU] Error, another memory region overlaps 0x%08lx\n",
              static_cast<uint64_t>(base_address));
      std::exit(EXIT_FAILURE);
    }
  }
  CPRINTF("[MMU] Register 0x%08x - 0x%08x with access flags %s\n", base_address,
          base_address + size,
          ELFIO::dump::str_segment_flag(access_flags).c_str());
  memory_regions.push_back(SegmentInfo{
      .base_address = base_address, .size = size, .flags = access_flags});

  // Invalidate any cached lookup.
  cached_region_index = static_cast<size_t>(-1);
  cached_code_valid = false;
  return true;
}

auto load(reg_t const address, void const *src, size_t const n_bytes,
          AccessFlags access_flags) -> bool {
  auto const it = std::ranges::find_if(
      memory_regions.begin(), memory_regions.end(), [address](auto const &seg) {
        auto const offset = address - seg.base_address;
        return (address >= seg.base_address) && offset < seg.size;
      });
  if (it == memory_regions.end()) {
    CPRINTF("[MMU] Error, cannot load at 0x%08x, no segment found\n", address);
    std::exit(EXIT_FAILURE);
  }
  auto const memory_region_access_flags = it->flags;
  bool const has_access =
      (memory_region_access_flags & access_flags) == access_flags;
  if (!has_access) {
    CPRINTF("[MMU] Error, cannot load %s segment in %s memory region\n",
            ELFIO::dump::str_segment_flag(access_flags).c_str(),
            ELFIO::dump::str_segment_flag(memory_region_access_flags).c_str());
    std::exit(EXIT_FAILURE);
  }
  auto const offset = address - it->base_address;
  bool const in_range = n_bytes <= (it->size - offset);
  if (!in_range) {
    CPRINTF("[MMU] Error, cannot load segment from 0x%08x - 0x%08lx, memory "
            "region ends at 0x%08x\n",
            address, address + n_bytes, address + it->size);
    std::exit(EXIT_FAILURE);
  }
  std::memcpy(main_memory.data() + address, src, n_bytes);
  return true;
}

auto fetch(reg_t const pc, Instruction &out) -> bool {
#ifdef NO_MMU
  if (!check_x_access(pc)) {
    return false;
  }
#else
  // Dedicated cache of the (single) executable region, used by the instruction
  // fetch. The interpreter fetches from the code region very frequently while
  // data accesses target a different region, so the shared cache above thrashes
  // between them. This lets the hot fetch skip the region lookup entirely.

  // Exclusive upper bound of the valid fetch range: a 4-byte instruction at pc
  // must lie fully inside the region, so the last fetchable PC is base + size
  // - 4.
  static auto cached_code_base = 0_reg;
  static auto cached_code_end = 0_reg;
  // Fast path: PC is inside the last validated executable region. The shared
  // access-check cache thrashes between the code and data regions on every
  // instruction, so the hot fetch uses this dedicated cache to skip the
  // region lookup entirely.

  // The PC range of an executable region is cached, so we can skip access
  // checks. This works out nicely because there is usually just one contiguous
  // executable region.
  if (cached_code_valid && pc >= cached_code_base &&
      pc <= cached_code_end - 4) {
    out = *(reinterpret_cast<Instruction *>(main_memory.data() + pc));
    return true;
  }
  if (!check_memory_access(pc, x_access_flag, 4)) {
    CPRINTF("[MMU] Warning, instruction access fault\n");
    return false;
  }
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
  auto const &seg = memory_regions[cached_region_index];
  cached_code_base = seg.base_address;
  cached_code_end = seg.base_address + seg.size;
  cached_code_valid = true;
#endif
  out = *(reinterpret_cast<Instruction *>(main_memory.data() + pc));
  return true;
}

extern "C" {

auto mmu_read(reg_t const address, void *dest, uint32_t const n_bytes) -> bool {
  if ((address & mmio_low_address) == 0U) {
    // Regular memory access
    if (!check_memory_access(address, r_access_flag, n_bytes)) {
      CPRINTF("[MMU] Warning, (memory) load access fault @ 0x%lx\n",
              static_cast<uint64_t>(address));
      return false;
    }
#ifdef PRINT_RW
    reg_t val = 0;
    std::memcpy(&val, main_memory.data() + address, n_bytes);
    CPRINTF("Read M[0x%lx] -> [ 0x%lx | %lu | %li ]\n",
            static_cast<uint64_t>(address), static_cast<uint64_t>(val),
            static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    std::memcpy(dest, main_memory.data() + address, n_bytes);
    return true;
  }
  // MMIO
  auto const base_address = address & ~page_mask;
  auto const it = mmio_device_map.find(base_address);
  if (it == mmio_device_map.end()) {
    CPRINTF("[MMU] Warning, (MMIO) load access fault\n");
    return false;
  }
  auto *const device = it->second;
  return device->read(address & page_mask, dest, n_bytes);
}

auto mmu_read_to_reg(reg_t const address, reg_t *dest, uint32_t const n_bytes,
                     bool const is_signed) -> bool {
  if (!(address & mmio_low_address)) {
// Regular memory access
#ifdef NO_MMU
    if (!check_r_access(address, n_bytes)) {
      CPRINTF("[MMU] Warning, (memory) load access fault @ 0x%lx\n",
              static_cast<uint64_t>(address));
      return false;
    }
#else
    if (!check_memory_access(address, r_access_flag, n_bytes)) {
      CPRINTF("[MMU] Warning, (memory) load access fault @ 0x%lx\n",
              static_cast<uint64_t>(address));
      return false;
    }
#endif
#ifdef PRINT_RW
    reg_t val = 0;
    std::memcpy(&val, main_memory.data() + address, n_bytes);
    CPRINTF("Read M[0x%lx] -> [ 0x%lx | %lu | %li ]\n",
            static_cast<uint64_t>(address), static_cast<uint64_t>(val),
            static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    // Small direct reads avoid the call overhead of std::memcpy and the
    // redundant zeroing of the destination register. Assigning a smaller
    // width into `reg_t` (32-bit) zero-extends the upper bits.
    auto const *src = main_memory.data() + address;
    switch (n_bytes) {
    case 1:
      *dest = *src;
      break;
    case 2:
      *dest = *reinterpret_cast<uint16_t const *>(src);
      break;
    case 4:
      *dest = *reinterpret_cast<uint32_t const *>(src);
      break;
    case 8:
      *dest = *reinterpret_cast<uint64_t const *>(src);
      break;
    default:
      *dest = 0;
      std::memcpy(dest, src, n_bytes);
      break;
    }
    if (is_signed && n_bytes < 4) {
      *dest = sign_extend(*dest, n_bytes << 3U);
    }
    return true;
  }
  // MMIO
  auto const base_address = address & ~page_mask;
  auto const it = mmio_device_map.find(base_address);
  if (it == mmio_device_map.end()) {
    CPRINTF("[MMU] Warning, (MMIO) load access fault\n");
    return false;
  }
  auto *const device = it->second;
  return device->read(address & page_mask, dest, n_bytes);
}

auto mmu_read_to_freg(reg_t const address, freg_t *dest, uint32_t const n_bytes)
    -> bool {
  if (!(address & mmio_low_address)) {
// Regular memory access
#ifdef NO_MMU
    if (!check_r_access(address, n_bytes)) {
      CPRINTF("[MMU] Warning, (memory) load access fault @ 0x%lx\n",
              static_cast<uint64_t>(address));
      return false;
    }
#else
    if (!check_memory_access(address, r_access_flag, n_bytes)) {
      CPRINTF("[MMU] Warning, (memory) load access fault @ 0x%lx\n",
              static_cast<uint64_t>(address));
      return false;
    }
#endif
#ifdef PRINT_RW
    freg_t val = 0;
    std::memcpy(&val, main_memory.data() + address, n_bytes);
    CPRINTF("Read M[0x%lx] -> [ 0x%lx | %lu | %li ]\n",
            static_cast<uint64_t>(address), static_cast<uint64_t>(val),
            static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    // Small direct reads avoid the call overhead of std::memcpy and the
    // redundant zeroing of the destination register. Assigning a smaller
    // width into `reg_t` (32-bit) zero-extends the upper bits.
    auto const *src = main_memory.data() + address;
    switch (n_bytes) {
    case 1:
      *dest = *src;
      break;
    case 2:
      *dest = *reinterpret_cast<uint16_t const *>(src);
      break;
    case 4:
      *dest = *reinterpret_cast<uint32_t const *>(src);
      break;
    case 8:
      *dest = *reinterpret_cast<uint64_t const *>(src);
      break;
    default:
      *dest = 0;
      std::memcpy(dest, src, n_bytes);
      break;
    }
    return true;
  }
  // MMIO
  auto const base_address = address & ~page_mask;
  auto const it = mmio_device_map.find(base_address);
  if (it == mmio_device_map.end()) {
    CPRINTF("[MMU] Warning, (MMIO) load access fault\n");
    return false;
  }
  auto *const device = it->second;
  return device->read(address & page_mask, dest, n_bytes);
}

auto mmu_write(reg_t const address, void const *src, uint32_t const n_bytes)
    -> bool {
  if ((address & mmio_low_address) == 0U) {
// Regular memory access
#ifdef NO_MMU
    if (!check_w_access(address, n_bytes)) {
      CPRINTF("[MMU] Warning, (memory) store access fault @ 0x%lx\n",
              static_cast<uint64_t>(address));
      return false;
    }
#else
    if (!check_memory_access(address, w_access_flag, n_bytes)) {
      CPRINTF("[MMU] Warning, (memory) store access fault @ 0x%lx\n",
              static_cast<uint64_t>(address));
      return false;
    }
#endif
#ifdef PRINT_RW
    reg_t val = 0;
    std::memcpy(&val, src, n_bytes);
    CPRINTF("Write M[0x%lx] <- [ 0x%lx | %lu | %li ]\n",
            static_cast<uint64_t>(address), static_cast<uint64_t>(val),
            static_cast<uint64_t>(val), static_cast<int64_t>(val));
#endif
    // Small direct writes avoid the call overhead of std::memcpy.
    auto *const dst = main_memory.data() + address;
    switch (n_bytes) {
    case 1:
      *dst = *static_cast<uint8_t const *>(src);
      break;
    case 2:
      *reinterpret_cast<uint16_t *>(dst) =
          *reinterpret_cast<uint16_t const *>(src);
      break;
    case 4:
      *reinterpret_cast<uint32_t *>(dst) =
          *reinterpret_cast<uint32_t const *>(src);
      break;
    default:
      std::memcpy(dst, src, n_bytes);
      break;
    }
    return true;
  }
  auto const base_address = address & ~page_mask;
  auto const it = mmio_device_map.find(base_address);
  if (it == mmio_device_map.end()) {
    CPRINTF("[MMU] Warning, (MMIO) store access fault\n");
    return false;
  }
  auto *const device = it->second;
  return device->write(address & page_mask, src, n_bytes);
}
} // extern "C"

// --- Private function definitions ---

auto check_x_access(reg_t const address) -> bool {
  return address >= rom_start && (address + 4) <= rom_start + rom_size;
}

auto check_r_access(reg_t const address, reg_t const n_bytes) -> bool {
  return (address >= rom_start &&
          ((address + n_bytes) <= rom_start + rom_size)) ||
         (address >= ram_start &&
          ((address + n_bytes) <= ram_start + ram_size));
}

auto check_w_access(reg_t const address, reg_t const n_bytes) -> bool {
  return address >= ram_start && (address + n_bytes) <= ram_start + ram_size;
}

auto check_memory_access(reg_t const address, AccessFlags const required_flags,
                         unsigned const required_bytes) -> bool {
  // TODO: What about reads that cross memory region boundaries?
  // Fast path: the vast majority of accesses hit the same region. Check the
  // cached region first, then fall back to a linear scan over the (very few)
  // registered segments. This avoids an unordered_map lookup on the hot path.
  if (cached_region_index < memory_regions.size()) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    auto const &seg = memory_regions[cached_region_index];
    auto const offset = address - seg.base_address;
    if (address >= seg.base_address && offset < seg.size &&
        required_bytes <= (seg.size - offset) &&
        (seg.flags & required_flags) == required_flags) {
      return true;
    }
  }
  for (size_t i = 0; i < memory_regions.size(); ++i) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    auto const &seg = memory_regions[i];
    auto const offset = address - seg.base_address;
    if (address >= seg.base_address && offset < seg.size &&
        required_bytes <= (seg.size - offset) &&
        (seg.flags & required_flags) == required_flags) {
      cached_region_index = i;
      return true;
    }
  }
  [[unlikely]] {
    CPRINTF("[MMU] No segment at 0x%08x\n", address);
    return false;
  }
}

} // namespace MMU