/**
 * @file
 * @author Daniel Schloms
 * @brief This header describes the simulated machine: its register widths
 * (XLEN, FLEN, VLEN), its memory layout and its memory mapped devices. Fixed at
 * build time for now.
 *
 * Only depends on the standard library: architecture/riscv.hpp derives reg_t
 * from it.
 */

#pragma once

#include <bit>
#include <cstdint>
#include <type_traits>

// Register widths in bits. Macros, as some code is selected by the
// preprocessor (#if MACHV_XLEN == 64); use machine::xlen etc. elsewhere.
// Integer registers: 32 or 64 (CMake option XLEN, default 32). Programs have
// to be built for the same XLEN.
#ifndef MACHV_XLEN
#define MACHV_XLEN 32
#endif
// Floating-point registers: 64 (F and D, single-precision values NaN-boxed).
// 32 (F only) would need a decoder without D.
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): used in #if
#define MACHV_FLEN 64
// Vector registers (CMake option VLEN, default 128). Programs for the V
// extension (riscv-vector-tests) have to be built for the same VLEN.
#ifndef MACHV_VLEN
#define MACHV_VLEN 128
#endif

// ROM and RAM base addresses (CMake options MEMORY_ROM_BASE, MEMORY_RAM_BASE)
#ifndef MACHV_ROM_BASE
#define MACHV_ROM_BASE 0x0
#endif
#ifndef MACHV_RAM_BASE
#define MACHV_RAM_BASE 0x00100000
#endif

namespace machine {

// --- Register widths ---

inline constexpr unsigned xlen = MACHV_XLEN;
inline constexpr unsigned flen = MACHV_FLEN;
inline constexpr unsigned vlen = MACHV_VLEN;

static_assert(xlen == 32 || xlen == 64, "XLEN must be 32 or 64");
static_assert(flen == 64, "The decoder has D, which needs FLEN 64");
static_assert(vlen >= 64 && vlen <= (1U << 16) && std::has_single_bit(vlen),
              "VLEN must be a power of 2 from 64 to 65536");

/// Unsigned integer of XLEN bits: the type of registers (reg_t) and addresses
using xlen_uint = std::conditional_t<xlen == 64, uint64_t, uint32_t>;

// --- Memory ---

// ROM (readable and executable), then RAM (readable and writable). The host
// memory array covers [0, memory_size).
inline constexpr xlen_uint rom_start = MACHV_ROM_BASE;
inline constexpr xlen_uint rom_size = 0x00100000;
inline constexpr xlen_uint ram_start = MACHV_RAM_BASE;
inline constexpr xlen_uint ram_size = 0x00100000;
inline constexpr xlen_uint memory_size = ram_start + ram_size;

static_assert(ram_start >= rom_start + rom_size,
              "RAM must be located after the ROM");
// --- Memory mapped devices ---

/**
 * @brief Address of a device, given as a 32 bit address: sign extended to
 * XLEN. On RV64, the devices are in the highest 2 GiB (0xffffffff80000000 and
 * above), which code in the lowest 2 GiB reaches with lui or auipc, like the
 * address 0x80000000 on RV32. Programs have to sign extend these addresses too.
 */
constexpr auto device_address(uint32_t const address) -> xlen_uint {
  return static_cast<xlen_uint>(static_cast<std::make_signed_t<xlen_uint>>(
      static_cast<int32_t>(address)));
}

// Addresses from here on (on RV32 those with the highest bit set, on RV64
// those of at least 0x80000000) are memory mapped devices (MMU)
inline constexpr xlen_uint mmio_low_address = device_address(0x80000000);

static_assert(memory_size <= 0x80000000U,
              "Memory must end below the memory mapped devices");

/// A memory mapped device: where it is, and whether the machine has it. A
/// constructor rather than designated initializers, which Sphinx (docs/)
/// cannot parse in the documented declarations.
struct Device {
  constexpr Device(xlen_uint const address, bool const present)
      : base_address(address), enabled(present) {}

  xlen_uint base_address;
  bool enabled;
};

// Exits the simulation when the guest writes (exit_code << 1) | 1, always
// present
inline constexpr xlen_uint tohost_address = device_address(0x80000000);

// Core local interruptor (mtime, mtimecmp). Timer interrupts are not delivered
// yet: no run loop calls Clint::update() or handles mip.MTI.
inline constexpr auto clint = Device(device_address(0x90000000), false);

// Frame buffer shown in a raylib window (CMake option VIDEO)
#ifdef MACHV_VIDEO
inline constexpr bool video_build = true;
#else
inline constexpr bool video_build = false;
#endif
inline constexpr auto video = Device(device_address(0x80001000), video_build);
inline constexpr int video_width = 640;
inline constexpr int video_height = 400;

// Key input from the video window (needs video)
inline constexpr auto keyboard =
    Device(device_address(0x80002000), video_build);
static_assert(!keyboard.enabled || video.enabled,
              "The keyboard reads from the video window");

} // namespace machine
