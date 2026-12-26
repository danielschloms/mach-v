/**
 * @file
 * @author Daniel Schloms
 * @brief Guest memory: the memory array, memory regions with access rights,
 * memory mapped devices and access-checked reads and writes.
 */

#pragma once

#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <elfloader/elfloader.hpp>
#include <machine/config.hpp>
#include <optional>
#include <periphery/memory_mapped_device.hpp>
#include <span>
#include <type_traits>

namespace MMU {

using machine::mmio_low_address;

/// Register the ROM and RAM regions (machine/config.hpp)
auto init() -> void;

/// The host memory array, guest address 0 at index 0
auto get_memory_pointer() -> uint8_t *;

/// Size of the memory array in bytes
auto get_memory_size() -> size_t;

/**
 * @brief Address ranges that may be accessed through the memory pointer
 * without access checks.
 *
 * Reads of n bytes at a are allowed if a + n <= read_end, writes if
 * write_begin <= a and a + n <= write_end.
 */
struct DirectAccessRanges {
  reg_t read_end = 0;    ///< End of readable memory
  reg_t write_begin = 0; ///< Start of writable memory
  reg_t write_end = 0;   ///< End of writable memory
  /// @name Immutable code
  /// Executable, not writable: decoded instructions in [exec_begin, exec_end)
  /// may be cached.
  ///@{
  reg_t exec_begin = 0;
  reg_t exec_end = 0;
  ///@}
};

/// The directly accessible ranges, valid until the next
/// register_memory_region()
auto get_direct_access_ranges() -> DirectAccessRanges;

// Only visible for the inline functions below
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
extern std::array<uint8_t, machine::memory_size> main_memory;
extern DirectAccessRanges direct_ranges;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

/// Whether plain memory at @a address can be read without a full access check
[[gnu::always_inline]] inline auto is_direct_read(reg_t const address,
                                                  uint32_t const n_bytes)
    -> bool {
  return n_bytes <= direct_ranges.read_end &&
         address <= direct_ranges.read_end - n_bytes;
}

/// Whether plain memory at @a address can be written without a full access
/// check
[[gnu::always_inline]] inline auto is_direct_write(reg_t const address,
                                                   uint32_t const n_bytes)
    -> bool {
  auto const size = direct_ranges.write_end - direct_ranges.write_begin;
  return n_bytes <= size &&
         (address - direct_ranges.write_begin) <= size - n_bytes;
}

/// Map @a device at its base address, which must be page aligned and not below
/// the MMIO range. It must not overlap another device. Else, this ends the
/// process with a message.
auto register_device(MemoryMappedDevice *device) -> void;

/// Add a memory region with @a access_flags; @a base_address and @a size
/// must be page aligned and the region must not overlap another. Else, this
/// ends the process with a message.
auto register_memory_region(reg_t base_address, unsigned size,
                            AccessFlags access_flags) -> void;

/// Copy @a src into memory at @a address, e.g. an ELF segment, without the
/// write check. False (nothing copied): not inside one memory region that has
/// @a access_flags.
auto load(reg_t address, void const *src, size_t n_bytes,
          AccessFlags access_flags) -> bool;

/// The @a n_bytes of guest memory at @a address for an access by the host on
/// behalf of the guest (e.g. semihosting). nullopt if they are not inside one
/// memory region that has @a access_flags (devices are not memory).
auto guest_span(reg_t address, reg_t n_bytes, AccessFlags access_flags)
    -> std::optional<std::span<uint8_t>>;

/// Fetch the instruction at @a pc into @a out. The upper 16 bits of a
/// compressed instruction are undefined. False (out untouched): access fault.
auto fetch(reg_t pc, Instruction &out) -> bool;

/// The address that caused the instruction access fault of a failed fetch() at
/// @a pc: @a pc, or @a pc + 2 if only the upper half of the instruction is not
/// executable
auto instruction_access_fault_address(reg_t pc) -> reg_t;

/// Guest read of @a n_bytes at @a address into @a dest, through the access
/// checks or from a memory mapped device. False: access fault.
auto mmu_read(reg_t address, void *dest, uint32_t n_bytes) -> bool;

/// mmu_read() into a register, sign extended if @a is_signed, else zero
/// extended
auto mmu_read_to_reg(reg_t address, reg_t *dest, uint32_t n_bytes,
                     bool is_signed) -> bool;

/// mmu_read() into a floating-point register, zero extended
auto mmu_read_to_freg(reg_t address, freg_t *dest, uint32_t n_bytes) -> bool;

/// Guest write of @a n_bytes from @a src at @a address. False: access fault.
auto mmu_write(reg_t address, void const *src, uint32_t n_bytes) -> bool;

/// The address that caused the last access fault of a guest read or write: that
/// of the first byte that is not accessible, or of the access if a device or
/// the end of a region caused it
auto memory_access_fault_address() -> reg_t;

/// Record a failed access for memory_access_fault_address(), so that the
/// callers need not keep the address. Also for accesses that are not allowed
/// although the memory is accessible (misaligned atomics). Returns false.
[[gnu::noinline, gnu::cold]] auto
memory_access_fault(reg_t address, uint32_t n_bytes, AccessFlags required_flags)
    -> bool;

#ifdef PRINT_RW
/// @name Trace of the memory accesses of the current instruction
/// Printed with its registers (CPU::reads, CPU::writes). All functions above
/// add their accesses; code that accesses plain memory directly has to call
/// trace_memory_read() or, after the write, trace_memory_write().
///@{
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
extern std::string traced_reads;
extern std::string traced_writes;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
auto trace_memory_read(reg_t address, uint32_t n_bytes) -> void;
auto trace_memory_write(reg_t address, uint32_t n_bytes) -> void;
///@}
#endif

/// mmu_read_to_reg(), without the function call for plain memory (nearly all
/// loads)
template <unsigned Bytes, bool Signed>
[[gnu::always_inline]] inline auto load(reg_t const address, reg_t *const dest)
    -> bool {
#ifndef PRINT_RW // traced by mmu_read_to_reg()
  if (is_direct_read(address, Bytes)) [[likely]] {
    using Value = std::conditional_t<
        Bytes == 1, uint8_t,
        std::conditional_t<Bytes == 2, uint16_t,
                           std::conditional_t<Bytes == 4, uint32_t, uint64_t>>>;
    Value value = 0;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    std::memcpy(&value, main_memory.data() + address, Bytes);
    if constexpr (Signed && Bytes < sizeof(reg_t)) {
      *dest = static_cast<reg_t>(static_cast<signed_reg_t>(
          static_cast<std::make_signed_t<Value>>(value)));
    } else {
      *dest = static_cast<reg_t>(value);
    }
    return true;
  }
#endif
  return mmu_read_to_reg(address, dest, Bytes, Signed);
}

/// mmu_write(), without the function call for plain memory (nearly all stores)
template <unsigned Bytes>
[[gnu::always_inline]] inline auto store(reg_t const address,
                                         void const *const src) -> bool {
#ifndef PRINT_RW // traced by mmu_write()
  if (is_direct_write(address, Bytes)) [[likely]] {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    std::memcpy(main_memory.data() + address, src, Bytes);
    return true;
  }
#endif
  return mmu_write(address, src, Bytes);
}

} // namespace MMU