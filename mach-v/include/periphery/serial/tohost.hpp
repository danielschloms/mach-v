/**
 * @file
 * @author Daniel Schloms
 * @brief Memory mapped device for communication with common test that
 * write to a special 'tohost' address to immediately terminate.
 */

#pragma once

#include <algorithm>
#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <isa/traits.hpp>
#include <periphery/memory_mapped_device.hpp>
#include <print>
#include <runner/exit.hpp>

/// The exit command of the tohost interface (riscv-tests): writing
/// (code << 1) | 1 exits with code (machine::request_exit())
class ToHostExit : public MemoryMappedDevice {
public:
  /// A tohost device at @a base_address
  ToHostExit(isa::addr_t const base_address, const char *name)
      : MemoryMappedDevice(base_address, 8, name) {}

  auto read(isa::addr_t const offset, void *dest, size_t const n_bytes)
      -> bool override {
    std::println(stderr,
                 "[ToHostExit] Warning, ToHostExit only supports write");
    (void)offset;
    (void)dest;
    (void)n_bytes;
    return false;
  }

  auto write(isa::addr_t const offset, void const *src, size_t const n_bytes)
      -> bool override {
    if (n_bytes > sizeof(signed_reg_t)) {
      std::println(stderr,
                   "[ToHostExit] Warning, ToHostExit only supports writes up "
                   "to {} bytes, ignoring everything beyond",
                   sizeof(signed_reg_t));
    }
    (void)offset;
    signed_reg_t value = 0;
    std::memcpy(&value, src, std::min(n_bytes, sizeof(value)));
    auto const lsb = static_cast<reg_t>(value) & 1U;
    // NOLINTNEXTLINE(bugprone-signed-bitwise): the code is signed
    auto const code = value >> 1;
    if (lsb != 1) {
      std::println(stderr,
                   "[ToHostExit] Warning, ToHostExit only supports exit call "
                   "with the least significant bit set, interpreting as exit");
    }
    std::println("[ToHostExit] Writing to host, code {}",
                 static_cast<int64_t>(code));
    machine::request_exit(code);
    return true;
  }
};