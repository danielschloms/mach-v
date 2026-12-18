/**
 * @file
 * @author Daniel Schloms
 * @brief This header describes the simulated machine: its memory layout and
 * its memory mapped devices. Fixed at build time for now.
 */

#pragma once

#include <architecture/riscv.hpp>

// ROM and RAM base addresses (CMake options MEMORY_ROM_BASE, MEMORY_RAM_BASE)
#ifndef MACHV_ROM_BASE
#define MACHV_ROM_BASE 0x0
#endif
#ifndef MACHV_RAM_BASE
#define MACHV_RAM_BASE 0x00100000
#endif

namespace machine {

// --- Memory ---

// ROM (readable and executable), then RAM (readable and writable). The host
// memory array covers [0, memory_size).
inline constexpr reg_t rom_start = MACHV_ROM_BASE;
inline constexpr reg_t rom_size = 0x00100000;
inline constexpr reg_t ram_start = MACHV_RAM_BASE;
inline constexpr reg_t ram_size = 0x00100000;
inline constexpr reg_t memory_size = ram_start + ram_size;

static_assert(ram_start >= rom_start + rom_size,
              "RAM must be located after the ROM");
// Addresses with the highest bit set are memory mapped devices (MMU)
static_assert(memory_size <= 0x80000000U,
              "Memory must end below the memory mapped devices");

// --- Memory mapped devices ---

struct Device {
  bool enabled;
  reg_t base_address;
};

// Exits the simulation when the guest writes (exit_code << 1) | 1, always
// present
inline constexpr reg_t tohost_address = 0x80000000;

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
