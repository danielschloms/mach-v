/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the map of the memory mapped devices.
 */

#include <algorithm>
#include <cstddef>
#include <isa/traits.hpp>
#include <machine/config.hpp>
#include <machine/device_map.hpp>
#include <periphery/memory_mapped_device.hpp>
#include <utility/message.hpp>

namespace machine {

auto DeviceMap::add(MemoryMappedDevice &device) -> void {
  auto const base_address = device.get_base_address();

  if (base_address < mmio_low_address) {
    message::fatal("[MMU] Error, device '{}' at 0x{:x} is below the MMIO range "
                   "(0x{:x})",
                   device.get_name(), base_address, mmio_low_address);
  }
  if (base_address % guest_page_size != 0) {
    message::fatal(
        "[MMU] Error, device '{}' at 0x{:x} is not aligned to 0x{:x}",
        device.get_name(), base_address, guest_page_size);
  }

  for (size_t page = 0; page < device.get_n_pages(); ++page) {
    auto const address =
        static_cast<isa::addr_t>(base_address + (page * guest_page_size));
    if (auto const *const other = find(address); other != nullptr) {
      message::fatal("[MMU] Error, devices '{}' and '{}' overlap at 0x{:x}",
                     other->get_name(), device.get_name(), address);
    }
  }
  devices_.push_back(&device);
}

auto DeviceMap::find(isa::addr_t const address) const -> MemoryMappedDevice * {
  auto const it = std::ranges::find_if(
      devices_, [address](auto const *const device) -> bool {
        // Whole pages. Huge if address is below the device.
        auto const offset =
            static_cast<isa::addr_t>(address - device->get_base_address());
        return offset / guest_page_size < device->get_n_pages();
      });
  return it == devices_.end() ? nullptr : *it;
}

} // namespace machine
