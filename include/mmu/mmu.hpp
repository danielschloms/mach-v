/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the API for the registration and usage memory
 * mapped devices.
 */

#pragma once

#include <architecture/float.hpp>
#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <elfloader/elfloader.hpp>
#include <periphery/memory_mapped_device.hpp>

namespace MMU {

inline constexpr auto mmio_low_address = 0x80000000;

auto init() -> void;

auto get_memory_pointer() -> uint8_t *;

auto get_memory_size() -> size_t;

/**
 * @brief Describes the address ranges that may be accessed directly through
 * the memory pointer, without any further access checks.
 *
 * Reads of n bytes at address a are allowed if a + n <= read_end, writes if
 * write_begin <= a and a + n <= write_end. Additionally describes the range
 * of immutable code.
 */
struct DirectAccessRanges {
  reg_t read_end = 0;
  reg_t write_begin = 0;
  reg_t write_end = 0;
  // Executable, but not writable: instructions in [exec_begin, exec_end)
  // cannot change after loading, so decoded instructions may be cached.
  reg_t exec_begin = 0;
  reg_t exec_end = 0;
};

/**
 * @brief Get the directly accessible memory ranges. Only valid until the next
 * call to register_memory_region().
 */
auto get_direct_access_ranges() -> DirectAccessRanges;

/**
 * @brief Register a memory mapped device at an address range.
 * @param device A pointer to the memory mapped device object
 * @returns True if successful, false otherwise
 */
auto register_device(MemoryMappedDevice *device) -> bool;

auto register_memory_region(reg_t base_address, unsigned size,
                            AccessFlags access_flags) -> bool;

auto load(reg_t address, void const *src, size_t n_bytes,
          AccessFlags access_flags) -> bool;

/**
 * @brief Fetch a 32-bit instruction from the given PC.
 * @returns True on success, in which case @a out is filled with the decoded
 *          instruction. Returns false (and @a out is untouched) on an access
 *          fault.
 */
auto fetch(reg_t const pc, Instruction &out) -> bool;

// We need C linkage to import these functions into a JIT context
extern "C" {
auto mmu_read(reg_t const address, void *dest, uint32_t const n_bytes) -> bool;

auto mmu_read_to_reg(reg_t const address, reg_t *dest, uint32_t const n_bytes,
                     bool const is_signed) -> bool;

auto mmu_read_to_freg(reg_t const address, freg_t *dest, uint32_t const n_bytes)
    -> bool;

auto mmu_write(reg_t const address, void const *src, uint32_t const n_bytes)
    -> bool;
}

} // namespace MMU