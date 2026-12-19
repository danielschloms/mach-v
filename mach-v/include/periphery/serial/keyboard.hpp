/**
 * @file
 * @author Daniel Schloms
 * @brief Memory mapped keyboard: state of a few keys (raylib input).
 */

#pragma once

#include <periphery/memory_mapped_device.hpp>
#include <periphery/serial/host_tty.hpp>
#include <raylib.h>
#include <stdint.h>

class Keyboard : public MemoryMappedDevice {
private:
  bool down_w_ = false;
  bool down_a_ = false;
  bool down_s_ = false;
  bool down_d_ = false;
  bool down_enter_ = false;
  bool down_p_ = false;
  bool down_o_ = false;
  bool down_esc_ = false;

public:
  Keyboard(reg_t const base_address, char const *name)
      : MemoryMappedDevice(base_address, 0x1000, name) {}

  auto read(reg_t const offset, void *dest, size_t const n_bytes)
      -> bool override {
    (void)n_bytes;
    if (offset != 0 || n_bytes != 4) {
      return false;
    }

    if ((IsKeyDown(KEY_W) && !down_w_) || (IsKeyUp(KEY_W) && down_w_)) {
      // W state changed
      down_w_ = !down_w_;
      *static_cast<uint8_t *>(dest) = 'w';
      *(static_cast<uint8_t *>(dest) + 1) = down_w_;
      *(static_cast<uint8_t *>(dest) + 2) = 1;
      return true;
    }
    if ((IsKeyDown(KEY_A) && !down_a_) || (IsKeyUp(KEY_A) && down_a_)) {
      // A state changed
      down_a_ = !down_a_;
      *static_cast<uint8_t *>(dest) = 'a';
      *(static_cast<uint8_t *>(dest) + 1) = down_a_;
      *(static_cast<uint8_t *>(dest) + 2) = 1;
      return true;
    }
    if ((IsKeyDown(KEY_S) && !down_s_) || (IsKeyUp(KEY_S) && down_s_)) {
      // S state changed
      down_s_ = !down_s_;
      *static_cast<uint8_t *>(dest) = 's';
      *(static_cast<uint8_t *>(dest) + 1) = down_s_;
      *(static_cast<uint8_t *>(dest) + 2) = 1;
      return true;
    }
    if ((IsKeyDown(KEY_D) && !down_d_) || (IsKeyUp(KEY_D) && down_d_)) {
      // D state changed
      down_d_ = !down_d_;
      *static_cast<uint8_t *>(dest) = 'd';
      *(static_cast<uint8_t *>(dest) + 1) = down_d_;
      *(static_cast<uint8_t *>(dest) + 2) = 1;
      return true;
    }
    if ((IsKeyDown(KEY_ENTER) && !down_enter_) ||
        (IsKeyUp(KEY_ENTER) && down_enter_)) {
      // Enter state changed
      down_enter_ = !down_enter_;
      *static_cast<uint8_t *>(dest) = '\n';
      *(static_cast<uint8_t *>(dest) + 1) = down_enter_;
      *(static_cast<uint8_t *>(dest) + 2) = 1;
      return true;
    }
    if ((IsKeyDown(KEY_P) && !down_p_) || (IsKeyUp(KEY_P) && down_p_)) {
      // Fire state changed
      down_p_ = !down_p_;
      *static_cast<uint8_t *>(dest) = 'p';
      *(static_cast<uint8_t *>(dest) + 1) = down_p_;
      *(static_cast<uint8_t *>(dest) + 2) = 1;
      return true;
    }
    if ((IsKeyDown(KEY_O) && !down_o_) || (IsKeyUp(KEY_O) && down_o_)) {
      // Fire state changed
      down_o_ = !down_o_;
      *static_cast<uint8_t *>(dest) = 'o';
      *(static_cast<uint8_t *>(dest) + 1) = down_o_;
      *(static_cast<uint8_t *>(dest) + 2) = 1;
      return true;
    }
    if ((IsKeyDown(KEY_ESCAPE) && !down_esc_) ||
        (IsKeyUp(KEY_ESCAPE) && down_esc_)) {
      // Fire state changed
      down_esc_ = !down_esc_;
      *static_cast<uint8_t *>(dest) = 27;
      *(static_cast<uint8_t *>(dest) + 1) = down_esc_;
      *(static_cast<uint8_t *>(dest) + 2) = 1;
      return true;
    }
    *static_cast<uint8_t *>(dest) = 0;
    *(static_cast<uint8_t *>(dest) + 1) = false;
    *(static_cast<uint8_t *>(dest) + 2) = 0;
    return true;
  }

  auto write(reg_t const offset, void const *src, size_t const n_bytes)
      -> bool override {
    (void)offset;
    (void)src;
    (void)n_bytes;
    return true;
  }
};