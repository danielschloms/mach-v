/**
 * @file
 * @author Daniel Schloms
 * @brief DeviceMap: the memory mapped devices of the machine by address.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <periphery/memory_mapped_device.hpp>
#include <vector>

namespace machine {

/// The memory mapped devices of the machine, found by the guest address of
/// their pages
class DeviceMap {
public:
  /// Map @a device at its base address, which must be page aligned and not
  /// below the MMIO range. It must not overlap another device. Else, this ends
  /// the process with a message. @a device has to live as long as the guest
  /// runs.
  auto add(MemoryMappedDevice &device) -> void;

  /// The device whose pages contain @a address, or nullptr
  [[nodiscard]] auto find(reg_t address) const -> MemoryMappedDevice *;

private:
  // Only a few, so a search is as good as a map. A vector can be initialized at
  // compile time (machine::instance).
  std::vector<MemoryMappedDevice *> devices_;
};

} // namespace machine
