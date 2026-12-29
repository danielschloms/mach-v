/**
 * @file
 * @author Daniel Schloms
 * @brief The guest memory and what the MMU knows about it. Accesses go through
 * mmu.hpp.
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <elfloader/elfloader.hpp>
#include <isa/traits.hpp>
#include <machine/config.hpp>
#include <vector>

namespace MMU {

/**
 * @brief Address ranges that may be accessed through the memory pointer
 * without access checks.
 *
 * Reads of n bytes at a are allowed if a + n <= read_end, writes if
 * write_begin <= a and a + n <= write_end.
 */
struct DirectAccessRanges {
  isa::addr_t read_end = 0;    ///< End of readable memory
  isa::addr_t write_begin = 0; ///< Start of writable memory
  isa::addr_t write_end = 0;   ///< End of writable memory
  /// @name Immutable code
  /// Executable, not writable: decoded instructions in [exec_begin, exec_end)
  /// may be cached.
  ///@{
  isa::addr_t exec_begin = 0;
  isa::addr_t exec_end = 0;
  ///@}
};

/// Only for the alignment: on hosts with larger pages, the offsets are the same
inline constexpr size_t host_page_size = 4096;

/// A part of the guest memory with the same access rights
struct MemoryRegion {
  isa::addr_t base_address = 0;
  unsigned size = 0;
  AccessFlags flags = 0;
};

/// The guest memory
///
/// The members used by most loads and stores of the guest are in the middle of
/// a host page. The registers and the PC, which every instruction stores, are
/// at the start of one (see CPU), and the host mistakes loads of data with the
/// same offset in a page for loads of these pending stores. direct_ranges at
/// the offset of the PC made the interpreter 2 % slower.
struct alignas(host_page_size) Memory {
  std::vector<MemoryRegion> regions;
  /// Index of the region of the last full access check, which is tried first
  size_t cached_region_index = 0;
  /// See memory_access_fault_address()
  isa::addr_t fault_address = 0;
  /// The memory, guest address 0 at index 0. Also aligned for vector accesses.
  alignas(host_page_size / 2) std::array<uint8_t, machine::memory_size> bytes{};
  /// Ranges that can be accessed without a full access check, recomputed
  /// whenever a region is registered
  DirectAccessRanges direct_ranges;
};

static_assert(offsetof(Memory, bytes) % host_page_size == host_page_size / 2 &&
              offsetof(Memory, direct_ranges) % host_page_size ==
                  host_page_size / 2);

} // namespace MMU
