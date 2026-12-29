/**
 * @file
 * @author Daniel Schloms
 * @brief Memory mapped keyboard: state of a few keys (raylib input).
 */

#pragma once

#include <array>
#include <isa/traits.hpp>
#include <periphery/memory_mapped_device.hpp>
#include <raylib.h>
#include <stdint.h>

/// Key presses and releases in the video window, for the guest
class Keyboard : public MemoryMappedDevice {
private:
  struct Key {
    KeyboardKey key;
    uint8_t code; // Reported to the guest
  };
  // In the order they are reported, when several keys change
  static constexpr auto keys = std::to_array<Key>({
      {.key = KEY_W, .code = 'w'},
      {.key = KEY_A, .code = 'a'},
      {.key = KEY_S, .code = 's'},
      {.key = KEY_D, .code = 'd'},
      {.key = KEY_ENTER, .code = '\n'},
      {.key = KEY_P, .code = 'p'}, // Fire
      {.key = KEY_O, .code = 'o'},
      {.key = KEY_ESCAPE, .code = 27},
  });
  std::array<bool, keys.size()> down_{};

public:
  /// A keyboard at @a base_address
  Keyboard(isa::addr_t const base_address, char const *name)
      : MemoryMappedDevice(base_address, 0x1000, name) {}

  /// Reports one key whose state changed: code, down, 1. Or 0, 0, 0 if none
  /// did.
  auto read(isa::addr_t const offset, void *dest, size_t const n_bytes)
      -> bool override {
    if (offset != 0 || n_bytes != 4) {
      return false;
    }

    auto *const bytes = static_cast<uint8_t *>(dest);
    for (auto i = size_t{0}; i < keys.size(); ++i) {
      auto const key = keys[i].key;
      auto &down = down_[i];
      if ((IsKeyDown(key) && !down) || (IsKeyUp(key) && down)) {
        down = !down;
        bytes[0] = keys[i].code;
        bytes[1] = static_cast<uint8_t>(down);
        bytes[2] = 1;
        return true;
      }
    }
    bytes[0] = 0;
    bytes[1] = 0;
    bytes[2] = 0;
    return true;
  }

  auto write(isa::addr_t const offset, void const *src, size_t const n_bytes)
      -> bool override {
    (void)offset;
    (void)src;
    (void)n_bytes;
    return true;
  }
};