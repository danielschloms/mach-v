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
// Integer registers: 32 (RV64 is not supported yet)
#define MACHV_XLEN 32
// Floating-point registers: 32 (F). The 64 bit paths (#if MACHV_FLEN == 64,
// NaN-boxed F values) are incomplete and D is not implemented.
#define MACHV_FLEN 32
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

static_assert(xlen == 32, "RV64 is not supported yet");
static_assert(flen == 32, "FLEN 64 (D) is not supported yet");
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
// Addresses with the highest bit set are memory mapped devices (MMU)
static_assert(memory_size <= 0x80000000U,
              "Memory must end below the memory mapped devices");

// --- Memory mapped devices ---

struct Device {
  bool enabled;
  xlen_uint base_address;
};

// Exits the simulation when the guest writes (exit_code << 1) | 1, always
// present
inline constexpr xlen_uint tohost_address = 0x80000000;

// Core local interruptor (mtime, mtimecmp). Timer interrupts are not delivered
// yet: no run loop calls Clint::update() or handles mip.MTI.
inline constexpr auto clint =
    Device{.enabled = false, .base_address = 0x90000000};

// Frame buffer shown in a raylib window
inline constexpr auto video =
    Device{.enabled = false, .base_address = 0x80001000};
inline constexpr int video_width = 640;
inline constexpr int video_height = 400;

// Key input from the video window (needs video)
inline constexpr auto keyboard =
    Device{.enabled = false, .base_address = 0x80002000};
static_assert(!keyboard.enabled || video.enabled,
              "The keyboard reads from the video window");

} // namespace machine
