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
#include <cstring>
#include <elfloader/elfloader.hpp>
#include <format>
#include <machine/config.hpp>
#include <mmu/mmu.hpp>
#include <optional>
#include <periphery/memory_mapped_device.hpp>
#include <span>
#include <string>
#include <unordered_map>
#include <utility/message.hpp>
#include <utility/utility.hpp>
#include <vector>

namespace MMU {

// --- Private constants & structs ---

struct SegmentInfo {
  reg_t base_address = 0;
  unsigned size = 0;
  AccessFlags flags = 0;
};

using machine::memory_size;
using machine::ram_size;
using machine::ram_start;
using machine::rom_size;
using machine::rom_start;
constexpr auto page_size = static_cast<unsigned>(machine::guest_page_size);
// reg_t, so that ~page_mask keeps the upper bits of RV64 addresses
constexpr auto page_mask = reg_t{page_size} - 1;

// --- Private globals ---

namespace {
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
auto mmio_device_map = std::unordered_map<reg_t, MemoryMappedDevice *>{};
auto memory_regions = std::vector<SegmentInfo>{};
// Cache of the last matched memory region index, to speed up the (very hot)
// access-check fast path. Invalidated whenever a region is registered.
auto cached_region_index = static_cast<size_t>(-1);
auto cached_code_valid = false;
// Base and upper bound of the cached executable region
auto cached_code_base = reg_t{0};
auto cached_code_end = reg_t{0};
// See memory_access_fault_address()
auto fault_address = reg_t{0};
} // namespace

std::array<uint8_t, memory_size> main_memory{0};
// Ranges that can be accessed without a full access check, recomputed whenever
// a memory region is registered
DirectAccessRanges direct_ranges{};
#ifdef PRINT_RW
std::string traced_reads;
std::string traced_writes;
#endif
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

// --- Private function declarations ---

auto check_memory_access(reg_t address, AccessFlags required_flags,
                         unsigned required_bytes) -> bool;

auto compute_direct_access_ranges() -> DirectAccessRanges;

// fetch() for a PC that is not in the cached executable region, or at its last
// 2 bytes
[[gnu::noinline, gnu::cold]] auto fetch_slow(reg_t pc, Instruction &out)
    -> bool;

// MMIO accesses are rare, so they are kept out of line to keep the (inlined)
// regular memory access paths small.
[[gnu::noinline, gnu::cold]] auto mmio_read(reg_t address, void *dest,
                                            uint32_t n_bytes) -> bool;

[[gnu::noinline, gnu::cold]] auto mmio_write(reg_t address, void const *src,
                                             uint32_t n_bytes) -> bool;

// memcpy(), but inline for a whole vector register at VLEN, a usual size
// of a vector load or store. With a size only known at run time, the compiler
// calls the library function. Not a switch over more sizes: its jump table
// costs more than it saves.
[[gnu::always_inline]] inline auto copy(void *const dest, void const *const src,
                                        uint32_t const n_bytes) -> void {
  constexpr uint32_t register_bytes = machine::vlen >> 3;
  if (n_bytes == register_bytes) {
    std::memcpy(dest, src, register_bytes);
  } else {
    std::memcpy(dest, src, n_bytes);
  }
}

#ifdef PRINT_RW
namespace {
// An access of up to 8 bytes as a number (hexadecimal with all digits, which
// show the size; unsigned; signed), a larger one (vectors) as its bytes
auto format_access(char const *const kind, char const *const arrow,
                   reg_t const address, void const *const data,
                   uint32_t const n_bytes) -> std::string {
  auto text = std::format("{} M[0x{:x}] {} [ ", kind, address, arrow);
  auto value = uint64_t{0};
  if (n_bytes <= sizeof(value)) {
    std::memcpy(&value, data, n_bytes);
    auto const unused_bits = (sizeof(value) - n_bytes) * 8;
    // NOLINTNEXTLINE(bugprone-signed-bitwise): an arithmetic shift
    auto const extended =
        static_cast<int64_t>(value << unused_bits) >> unused_bits;
    text += std::format("0x{:0{}x} | {} | {} ", value, n_bytes * 2, value,
                        extended);
  } else {
    for (auto const byte :
         std::span{static_cast<uint8_t const *>(data), n_bytes}) {
      text += std::format("{:02x} ", byte);
    }
  }
  return text + "]\n";
}
} // namespace

auto trace_memory_read(reg_t const address, uint32_t const n_bytes) -> void {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  auto const *const data = main_memory.data() + address;
  traced_reads += format_access("Read", "->", address, data, n_bytes);
}

auto trace_memory_write(reg_t const address, uint32_t const n_bytes) -> void {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  auto const *const data = main_memory.data() + address;
  traced_writes += format_access("Write", "<-", address, data, n_bytes);
}
#endif

// --- Public function definitions ---

auto init() -> void {
  register_memory_region(rom_start, rom_size, x_access_flag | r_access_flag);
  register_memory_region(ram_start, ram_size, w_access_flag | r_access_flag);
}

auto get_memory_pointer() -> uint8_t * { return main_memory.data(); }

auto get_memory_size() -> size_t { return main_memory.size(); }

auto get_direct_access_ranges() -> DirectAccessRanges { return direct_ranges; }

auto compute_direct_access_ranges() -> DirectAccessRanges {
  auto ranges = DirectAccessRanges{};

  // Readable: contiguous readable regions starting at address 0
  auto extended = true;
  while (extended) {
    extended = false;
    for (auto const &seg : memory_regions) {
      if (seg.base_address == ranges.read_end &&
          (seg.flags & r_access_flag) == r_access_flag) {
        ranges.read_end += seg.size;
        extended = true;
      }
    }
  }

  // Writable: the largest writable (and readable, as stores are usually
  // followed by loads) region
  for (auto const &seg : memory_regions) {
    constexpr AccessFlags flags = w_access_flag | r_access_flag;
    if ((seg.flags & flags) == flags &&
        seg.size > (ranges.write_end - ranges.write_begin)) {
      ranges.write_begin = seg.base_address;
      ranges.write_end = seg.base_address + seg.size;
    }
  }

  // Immutable code: the largest executable region that is not writable
  for (auto const &seg : memory_regions) {
    if ((seg.flags & x_access_flag) == x_access_flag &&
        (seg.flags & w_access_flag) == 0 &&
        seg.size > (ranges.exec_end - ranges.exec_begin)) {
      ranges.exec_begin = seg.base_address;
      ranges.exec_end = seg.base_address + seg.size;
    }
  }

  // Never allow direct accesses outside of main memory or into MMIO space
  auto const limit = std::min<reg_t>(memory_size, mmio_low_address);
  ranges.read_end = std::min(ranges.read_end, limit);
  ranges.write_end = std::min(ranges.write_end, limit);
  ranges.write_begin = std::min(ranges.write_begin, ranges.write_end);
  ranges.exec_end = std::min(ranges.exec_end, limit);
  ranges.exec_begin = std::min(ranges.exec_begin, ranges.exec_end);
  return ranges;
}

auto register_device(MemoryMappedDevice *device) -> void {
  auto const base_address = device->get_base_address();

  if (base_address < mmio_low_address) {
    message::fatal("[MMU] Error, device '{}' at 0x{:x} is below the MMIO range "
                   "(0x{:x})",
                   device->get_name(), base_address, mmio_low_address);
  }
  if ((base_address & page_mask) != 0U) {
    message::fatal(
        "[MMU] Error, device '{}' at 0x{:x} is not aligned to 0x{:x}",
        device->get_name(), base_address, page_size);
  }

  for (size_t page = 0; page < device->get_n_pages(); ++page) {
    auto const address = static_cast<reg_t>(base_address + (page * page_size));
    auto const [it, inserted] = mmio_device_map.try_emplace(address, device);
    if (!inserted) {
      message::fatal("[MMU] Error, devices '{}' and '{}' overlap at 0x{:x}",
                     it->second->get_name(), device->get_name(), address);
    }
  }
}

auto register_memory_region(reg_t const base_address, unsigned const size,
                            AccessFlags const access_flags) -> void {

  if (base_address % page_size != 0 || size % page_size != 0) {
    message::fatal("[MMU] Error, memory region at 0x{:x} (0x{:x} B) is not "
                   "aligned to 0x{:x}",
                   base_address, size, page_size);
  }

  // Reject overlapping regions
  auto const new_end = base_address + size;
  for (auto const &seg : memory_regions) {
    auto const old_end = seg.base_address + seg.size;
    if (base_address < old_end && new_end > seg.base_address) {
      message::fatal("[MMU] Error, memory regions at 0x{:x} and 0x{:x} overlap",
                     seg.base_address, base_address);
    }
  }
  memory_regions.push_back(SegmentInfo{
      .base_address = base_address,
      .size = size,
      .flags = access_flags,
  });

  // Invalidate any cached lookup
  cached_region_index = static_cast<size_t>(-1);
  cached_code_valid = false;
  direct_ranges = compute_direct_access_ranges();
}

auto load(reg_t const address, void const *src, size_t const n_bytes,
          AccessFlags const access_flags) -> bool {
  auto const dest = guest_span(address, n_bytes, access_flags);
  if (!dest) {
    return false;
  }
  if (n_bytes != 0) {
    std::memcpy(dest->data(), src, n_bytes);
  }
  return true;
}

auto guest_span(reg_t const address, reg_t const n_bytes,
                AccessFlags const access_flags)
    -> std::optional<std::span<uint8_t>> {
  auto const contains_range = [=](auto const &seg) -> bool {
    // Without address + n_bytes, which may overflow
    return address >= seg.base_address &&
           address - seg.base_address <= seg.size &&
           n_bytes <= seg.size - (address - seg.base_address) &&
           (seg.flags & access_flags) == access_flags;
  };
  if (!std::ranges::any_of(memory_regions, contains_range)) {
    return std::nullopt;
  }
  return std::span{main_memory}.subspan(address, n_bytes);
}

auto fetch(reg_t const pc, Instruction &out) -> bool {
  // The PC range of an executable region is cached, so we can skip access
  // checks. This works out nicely because there is usually just one contiguous
  // executable region.
  if (!cached_code_valid || pc < cached_code_base || pc > cached_code_end - 4)
      [[unlikely]] {
    return fetch_slow(pc, out);
  }
  // cppcheck-suppress bufferAccessOutOfBounds
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  std::memcpy(&out, main_memory.data() + pc, sizeof(out));
  return true;
}

auto fetch_slow(reg_t const pc, Instruction &out) -> bool {
  // In halves, as a compressed instruction may be the last one of a region,
  // with nothing executable after it
  if (!check_memory_access(pc, x_access_flag, 2)) {
    return false;
  }
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
  auto const &seg = memory_regions[cached_region_index];
  cached_code_base = seg.base_address;
  cached_code_end = seg.base_address + seg.size;
  cached_code_valid = true;

  uint16_t low = 0;
  uint16_t high = 0;
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  std::memcpy(&low, main_memory.data() + pc, sizeof(low));
  if ((low & 3U) == 3U) {
    // 32 bits wide
    if (!check_memory_access(pc + 2, x_access_flag, 2)) {
      return false;
    }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    std::memcpy(&high, main_memory.data() + pc + 2, sizeof(high));
  }
  out = low | (static_cast<Instruction>(high) << 16U);
  return true;
}

auto instruction_access_fault_address(reg_t const pc) -> reg_t {
  return check_memory_access(pc, x_access_flag, 2) ? pc + 2 : pc;
}

auto mmu_read(reg_t const address, void *dest, uint32_t const n_bytes) -> bool {
  if ((address & mmio_low_address) == 0U) {
    // Regular memory access
    if (!is_direct_read(address, n_bytes) &&
        !check_memory_access(address, r_access_flag, n_bytes)) {
      return memory_access_fault(address, n_bytes, r_access_flag);
    }
#ifdef PRINT_RW
    trace_memory_read(address, n_bytes);
#endif
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    copy(dest, main_memory.data() + address, n_bytes);
    return true;
  }
  return mmio_read(address, dest, n_bytes);
}

auto mmu_read_to_reg(reg_t const address, reg_t *dest, uint32_t const n_bytes,
                     bool const is_signed) -> bool {
  if ((address & mmio_low_address) == 0U) {
    // Regular memory access
    if (!is_direct_read(address, n_bytes) &&
        !check_memory_access(address, r_access_flag, n_bytes)) {
      return memory_access_fault(address, n_bytes, r_access_flag);
    }
#ifdef PRINT_RW
    trace_memory_read(address, n_bytes);
#endif
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    auto const *src = main_memory.data() + address;
    switch (n_bytes) {
    case 1:
      *dest = *src;
      break;
    case 2: {
      uint16_t val = 0;
      std::memcpy(&val, src, 2);
      *dest = val;
      break;
    }
    case 4: {
      uint32_t val = 0;
      std::memcpy(&val, src, 4);
      *dest = val;
      break;
    }
    case 8: {
      uint64_t val = 0;
      std::memcpy(&val, src, 8);
      *dest = val;
      break;
    }
    default:
      return false;
    }
    if (is_signed && n_bytes < sizeof(reg_t)) {
      *dest = sign_extend(*dest, n_bytes << 3U);
    }
    return true;
  }
  // Devices read the low n_bytes, the rest is extended like from memory
  reg_t value = 0;
  if (!mmio_read(address, &value, n_bytes)) {
    return false;
  }
  *dest = is_signed && n_bytes < sizeof(reg_t)
              ? sign_extend(value, n_bytes << 3U)
              : value;
  return true;
}

auto mmu_read_to_freg(reg_t const address, freg_t *dest, uint32_t const n_bytes)
    -> bool {
  if ((address & mmio_low_address) == 0U) {
    // Regular memory access
    if (!is_direct_read(address, n_bytes) &&
        !check_memory_access(address, r_access_flag, n_bytes)) {
      return memory_access_fault(address, n_bytes, r_access_flag);
    }
#ifdef PRINT_RW
    trace_memory_read(address, n_bytes);
#endif
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    auto const *src = main_memory.data() + address;
    switch (n_bytes) {
    case 1:
      *dest = *src;
      break;
    case 2: {
      uint16_t val = 0;
      std::memcpy(&val, src, 2);
      *dest = val;
      break;
    }
    case 4: {
      uint32_t val = 0;
      std::memcpy(&val, src, 4);
      *dest = val;
      break;
    }
    case 8: {
      uint64_t val = 0;
      std::memcpy(&val, src, 8);
      *dest = val;
      break;
    }
    default:
      return false;
    }
    return true;
  }
  return mmio_read(address, dest, n_bytes);
}

auto mmu_write(reg_t const address, void const *src, uint32_t const n_bytes)
    -> bool {
  if ((address & mmio_low_address) == 0U) {
    // Regular memory access
    if (!is_direct_write(address, n_bytes) &&
        !check_memory_access(address, w_access_flag, n_bytes)) {
      return memory_access_fault(address, n_bytes, w_access_flag);
    }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    auto *const dst = main_memory.data() + address;
    switch (n_bytes) {
    case 1:
      *dst = *static_cast<uint8_t const *>(src);
      break;
    case 2:
      std::memcpy(dst, src, 2);
      break;
    case 4:
      std::memcpy(dst, src, 4);
      break;
    case 8:
      std::memcpy(dst, src, 8);
      break;
    default:
      copy(dst, src, n_bytes);
      break;
    }
#ifdef PRINT_RW
    trace_memory_write(address, n_bytes);
#endif
    return true;
  }
  return mmio_write(address, src, n_bytes);
}

auto memory_access_fault_address() -> reg_t { return fault_address; }

// --- Private function definitions ---

auto memory_access_fault(reg_t const address, uint32_t const n_bytes,
                         AccessFlags const required_flags) -> bool {
  fault_address = address;
  for (reg_t i = 0; i < n_bytes; ++i) {
    if (!check_memory_access(address + i, required_flags, 1)) {
      fault_address = address + i;
      break;
    }
  }
  return false;
}

auto mmio_read(reg_t const address, void *dest, uint32_t const n_bytes)
    -> bool {
  auto const base_address = address & ~page_mask;
  auto const it = mmio_device_map.find(base_address);
  if (it == mmio_device_map.end()) {
    return memory_access_fault(address, n_bytes, r_access_flag);
  }
  auto *const device = it->second;
  if (!device->read(address - device->get_base_address(), dest, n_bytes)) {
    return memory_access_fault(address, n_bytes, r_access_flag);
  }
#ifdef PRINT_RW
  traced_reads += format_access("Read", "->", address, dest, n_bytes);
#endif
  return true;
}

auto mmio_write(reg_t const address, void const *src, uint32_t const n_bytes)
    -> bool {
  auto const base_address = address & ~page_mask;
  auto const it = mmio_device_map.find(base_address);
  if (it == mmio_device_map.end()) {
    return memory_access_fault(address, n_bytes, w_access_flag);
  }
  auto *const device = it->second;
  if (!device->write(address - device->get_base_address(), src, n_bytes)) {
    return memory_access_fault(address, n_bytes, w_access_flag);
  }
#ifdef PRINT_RW
  traced_writes += format_access("Write", "<-", address, src, n_bytes);
#endif
  return true;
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
  return false;
}

} // namespace MMU