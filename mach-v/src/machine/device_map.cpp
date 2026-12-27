/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the map of the memory mapped devices.
 */

#include <architecture/riscv.hpp>
#include <cstddef>
#include <machine/config.hpp>
#include <machine/device_map.hpp>
#include <periphery/memory_mapped_device.hpp>
#include <utility/message.hpp>

namespace machine {

namespace {
constexpr auto page_mask = guest_page_size - 1;
} // namespace

auto DeviceMap::add(MemoryMappedDevice &device) -> void {
  auto const base_address = device.get_base_address();

  if (base_address < mmio_low_address) {
    message::fatal("[MMU] Error, device '{}' at 0x{:x} is below the MMIO range "
                   "(0x{:x})",
                   device.get_name(), base_address, mmio_low_address);
  }
  if ((base_address & page_mask) != 0U) {
    message::fatal(
        "[MMU] Error, device '{}' at 0x{:x} is not aligned to 0x{:x}",
        device.get_name(), base_address, guest_page_size);
  }

  for (size_t page = 0; page < device.get_n_pages(); ++page) {
    auto const address =
        static_cast<reg_t>(base_address + (page * guest_page_size));
    auto const [it, inserted] = pages_.try_emplace(address, &device);
    if (!inserted) {
      message::fatal("[MMU] Error, devices '{}' and '{}' overlap at 0x{:x}",
                     it->second->get_name(), device.get_name(), address);
    }
  }
}

auto DeviceMap::find(reg_t const address) const -> MemoryMappedDevice * {
  auto const it = pages_.find(address & ~page_mask);
  return it == pages_.end() ? nullptr : it->second;
}

} // namespace machine
