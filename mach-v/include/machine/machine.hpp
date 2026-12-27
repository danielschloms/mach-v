/**
 * @file
 * @author Daniel Schloms
 * @brief Machine: the state of the simulated machine outside of its hart.
 */

#pragma once

#include <machine/device_map.hpp>
#include <mmu/memory.hpp>
#include <semihosting/state.hpp>

namespace machine {

/// The state of the simulated machine outside of its hart (CPU)
struct Machine {
  MMU::Memory memory;             ///< Memory, its regions and access rights
  DeviceMap devices;              ///< Memory mapped devices
  semihosting::State semihosting; ///< Files opened by the guest
};

/// The simulated machine. A static object, as its parts need constant
/// addresses: compiled code and the instruction handlers contain them.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
extern Machine instance;

} // namespace machine
