/**
 * @file
 * @author Daniel Schloms
 * @brief The simulated machine, fixed at build time: memory layout and memory
 * mapped devices.
 */

#pragma once

#include <cstdint>
#include <isa/traits.hpp>
#include <type_traits>

#ifndef MACHV_ROM_BASE
/// ROM base address (CMake option MEMORY_ROM_BASE)
#define MACHV_ROM_BASE 0x0
#endif
#ifndef MACHV_RAM_BASE
/// RAM base address (CMake option MEMORY_RAM_BASE)
#define MACHV_RAM_BASE 0x00100000
#endif

namespace machine {

/// @name Memory
/// ROM (readable and executable), then RAM (readable and writable). The host
/// memory array covers [0, memory_size).
///@{
inline constexpr isa::addr_t rom_start = MACHV_ROM_BASE;
inline constexpr isa::addr_t rom_size = 0x00100000;
inline constexpr isa::addr_t ram_start = MACHV_RAM_BASE;
inline constexpr isa::addr_t ram_size = 0x00100000;
inline constexpr isa::addr_t memory_size = ram_start + ram_size;
/// Memory regions and devices cover whole pages of this size, on every host
inline constexpr isa::addr_t guest_page_size = 0x1000;
///@}

static_assert(ram_start >= rom_start + rom_size,
              "RAM must be located after the ROM");
static_assert(rom_start % guest_page_size == 0 &&
                  rom_size % guest_page_size == 0 &&
                  ram_start % guest_page_size == 0 &&
                  ram_size % guest_page_size == 0,
              "ROM and RAM must consist of whole pages");

/**
 * @brief A device address, given as 32 bits and sign extended to XLEN.
 *
 * On RV64, devices are in the highest 2 GiB, which lui reaches like 0x80000000
 * on RV32. Guest programs must sign extend these addresses too.
 */
constexpr auto device_address(uint32_t const address) -> isa::addr_t {
  return static_cast<isa::addr_t>(static_cast<std::make_signed_t<isa::addr_t>>(
      static_cast<int32_t>(address)));
}

/// Addresses from here on are memory mapped devices
inline constexpr isa::addr_t mmio_low_address = device_address(0x80000000);

static_assert(memory_size <= 0x80000000U,
              "Memory must end below the memory mapped devices");

/// A memory mapped device: where it is, and whether the machine has it
// A constructor, as Sphinx cannot parse designated initializers.
struct Device {
  /// A device at @a address, present if @a present
  constexpr Device(isa::addr_t const address, bool const present)
      : base_address(address), enabled(present) {}

  isa::addr_t base_address; ///< First register
  bool enabled;             ///< The machine has it
};

/// Exits the simulation when the guest writes (exit_code << 1) | 1 (always
/// present)
inline constexpr isa::addr_t tohost_address = device_address(0x80000000);

/// Core local interruptor (mtime, mtimecmp). Not enabled: no run loop
/// delivers timer interrupts yet.
inline constexpr auto clint = Device(device_address(0x90000000), false);

/// Built with the video and keyboard devices (CMake option VIDEO)
#ifdef MACHV_VIDEO
inline constexpr bool video_build = true;
#else
inline constexpr bool video_build = false;
#endif
/// Frame buffer shown in a raylib window
inline constexpr auto video = Device(device_address(0x80001000), video_build);
inline constexpr int video_width = 640;  ///< Pixels
inline constexpr int video_height = 400; ///< Pixels

/// Key input from the video window
inline constexpr auto keyboard =
    Device(device_address(0x80002000), video_build);
static_assert(!keyboard.enabled || video.enabled,
              "The keyboard reads from the video window");

} // namespace machine
