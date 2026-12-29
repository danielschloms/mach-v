/**
 * @file
 * @author Daniel Schloms
 * @brief MemoryMappedDevice, the base class of emulated devices.
 */

#pragma once

#include <cstddef>
#include <isa/traits.hpp>
#include <machine/config.hpp>

/**
 * @brief A device whose registers are mapped into guest memory.
 *
 * The MMU routes accesses to its pages to read() and write(), with the offset
 * from the base address.
 */
class MemoryMappedDevice {
private:
  isa::addr_t base_address_;
  size_t n_pages_;
  char const *name_;

public:
  /// @name Not copyable or movable
  ///@{
  MemoryMappedDevice(MemoryMappedDevice const &) = delete;
  MemoryMappedDevice(MemoryMappedDevice &&) = delete;
  auto operator=(MemoryMappedDevice const &) -> MemoryMappedDevice & = delete;
  auto operator=(MemoryMappedDevice &&) -> MemoryMappedDevice & = delete;
  ///@}
  virtual ~MemoryMappedDevice() = default;
  /// Guest address of the first register
  [[nodiscard]] auto get_base_address() const -> isa::addr_t {
    return base_address_;
  }
  /// Pages (machine::guest_page_size) the device covers
  [[nodiscard]] auto get_n_pages() const -> size_t { return n_pages_; }
  /// Name, for messages
  [[nodiscard]] auto get_name() const -> char const * { return name_; }

  MemoryMappedDevice() = delete;
  /// A device of @a device_size bytes at @a base_address
  MemoryMappedDevice(isa::addr_t const base_address, size_t const device_size,
                     char const *name)
      : base_address_(base_address),
        n_pages_((device_size + machine::guest_page_size - 1) /
                 machine::guest_page_size),
        name_(name) {}

  /// Read @a n_bytes at @a offset into @a dest. False: invalid access, without
  /// side effects, as compiled code lets the interpreter repeat it.
  virtual auto read(isa::addr_t offset, void *dest, size_t n_bytes) -> bool = 0;
  /// Write @a n_bytes from @a src at @a offset. False: as for read()
  virtual auto write(isa::addr_t offset, void const *src, size_t n_bytes)
      -> bool = 0;
};