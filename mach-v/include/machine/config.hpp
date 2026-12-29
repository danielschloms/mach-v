/**
 * @file
 * @author Daniel Schloms
 * @brief The simulated machine, fixed at build time: register widths, memory
 * layout and memory mapped devices.
 *
 * Only depends on the standard library, as isa/traits.hpp and
 * architecture/riscv.hpp derive isa::addr_t and reg_t from it.
 */

#pragma once

#include <bit>
#include <cstdint>
#include <type_traits>

// Register widths in bits, as macros for #if; elsewhere use machine::xlen etc.
// Guest programs must be built for the same XLEN and VLEN.
#ifndef MACHV_XLEN
/// XLEN: 32 or 64 (CMake option XLEN)
#define MACHV_XLEN 32
#endif
/// FLEN: 64, as the decoder has D. Single-precision values are NaN-boxed.
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): used in #if
#define MACHV_FLEN 64
#ifndef MACHV_VLEN
/// VLEN (CMake option VLEN)
#define MACHV_VLEN 128
#endif

#ifndef MACHV_ROM_BASE
/// ROM base address (CMake option MEMORY_ROM_BASE)
#define MACHV_ROM_BASE 0x0
#endif
#ifndef MACHV_RAM_BASE
/// RAM base address (CMake option MEMORY_RAM_BASE)
#define MACHV_RAM_BASE 0x00100000
#endif

namespace machine {

inline constexpr unsigned xlen = MACHV_XLEN; ///< Integer register width
inline constexpr unsigned flen = MACHV_FLEN; ///< FP register width
inline constexpr unsigned vlen = MACHV_VLEN; ///< Vector register width

static_assert(xlen == 32 || xlen == 64, "XLEN must be 32 or 64");
static_assert(flen == 64, "The decoder has D, which needs FLEN 64");
static_assert(vlen >= 64 && vlen <= (1U << 16) && std::has_single_bit(vlen),
              "VLEN must be a power of 2 from 64 to 65536");

/// Unsigned integer of XLEN bits: the type of registers (reg_t) and
/// addresses (isa::addr_t)
using xlen_uint = std::conditional_t<xlen == 64, uint64_t, uint32_t>;

/// @name Memory
/// ROM (readable and executable), then RAM (readable and writable). The host
/// memory array covers [0, memory_size).
///@{
inline constexpr xlen_uint rom_start = MACHV_ROM_BASE;
inline constexpr xlen_uint rom_size = 0x00100000;
inline constexpr xlen_uint ram_start = MACHV_RAM_BASE;
inline constexpr xlen_uint ram_size = 0x00100000;
inline constexpr xlen_uint memory_size = ram_start + ram_size;
/// Memory regions and devices cover whole pages of this size, on every host
inline constexpr xlen_uint guest_page_size = 0x1000;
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
constexpr auto device_address(uint32_t const address) -> xlen_uint {
  return static_cast<xlen_uint>(static_cast<std::make_signed_t<xlen_uint>>(
      static_cast<int32_t>(address)));
}

/// Addresses from here on are memory mapped devices
inline constexpr xlen_uint mmio_low_address = device_address(0x80000000);

static_assert(memory_size <= 0x80000000U,
              "Memory must end below the memory mapped devices");

/// A memory mapped device: where it is, and whether the machine has it
// A constructor, as Sphinx cannot parse designated initializers.
struct Device {
  /// A device at @a address, present if @a present
  constexpr Device(xlen_uint const address, bool const present)
      : base_address(address), enabled(present) {}

  xlen_uint base_address; ///< First register
  bool enabled;           ///< The machine has it
};

/// Exits the simulation when the guest writes (exit_code << 1) | 1 (always
/// present)
inline constexpr xlen_uint tohost_address = device_address(0x80000000);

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
