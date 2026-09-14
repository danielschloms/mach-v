/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the API for an emulated 16550 UART.
 * A datasheet can be found at https://caro.su/msx/ocm_de1/16550.pdf.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <periphery/memory_mapped_device.hpp>
#include <termios.h>

inline constexpr auto offset_rbr = 0x0; // R
inline constexpr auto offset_thr = 0x0; // W
inline constexpr auto offset_ier = 0x1; // R/W
inline constexpr auto offset_isr = 0x2; // R
inline constexpr auto offset_fcr = 0x2; // W
inline constexpr auto offset_lcr = 0x3; // R/W
inline constexpr auto offset_mcr = 0x4; // R/W
inline constexpr auto offset_lsr = 0x5; // R
inline constexpr auto offset_msr = 0x6; // R
inline constexpr auto offset_spr = 0x7; // R/W

inline constexpr uint8_t rbr_reset_value = 0x0;
inline constexpr uint8_t thr_reset_value = 0x0;
inline constexpr uint8_t ier_reset_value = 0x0;
inline constexpr uint8_t isr_reset_value = 0x1;
inline constexpr uint8_t fcr_reset_value = 0x0;
inline constexpr uint8_t lcr_reset_value = 0x0;
inline constexpr uint8_t mcr_reset_value = 0x0;
inline constexpr uint8_t lsr_reset_value = 0x60;
inline constexpr uint8_t msr_reset_value = 0x0;
inline constexpr uint8_t spr_reset_value = 0x0;

class Uart : MemoryMappedDevice {

private:
  speed_t baudrate_ = B0;

  uint8_t rbr_ = rbr_reset_value; // R
  uint8_t thr_ = thr_reset_value; // W
  uint8_t ier_ = ier_reset_value; // R/W
  uint8_t isr_ = isr_reset_value; // R
  uint8_t fcr_ = fcr_reset_value; // W
  uint8_t lcr_ = lcr_reset_value; // R/W
  uint8_t mcr_ = mcr_reset_value; // R/W
  uint8_t lsr_ = lsr_reset_value; // R
  uint8_t msr_ = msr_reset_value; // R
  uint8_t spr_ = spr_reset_value; // R/W

public:
  Uart(reg_t const base_address, speed_t const baudrate)
      : MemoryMappedDevice(base_address), baudrate_(baudrate) {
    std::printf("[UART] Creating UART at address 0x%08lx",
                static_cast<uint64_t>(base_address));
  }

  auto read(reg_t const offset, size_t const n_bytes) -> void override {
    switch (offset) {
    case offset_rbr:
      break;
    case offset_ier:
      break;
    case offset_isr:
      break;
    case offset_lcr:
      break;
    case offset_mcr:
      break;
    case offset_lsr:
      break;
    case offset_msr:
      break;
    case offset_spr:
      break;
    default:
      std::printf("[UART] Warning, invalid address offset 0x%lx for read\n",
                  static_cast<uint64_t>(offset));
      std::exit(EXIT_FAILURE);
      break;
    }
  }

  auto write(reg_t const offset, size_t const n_bytes) -> void override {
    switch (offset) {
    case offset_thr:
      break;
    case offset_ier:
      break;
    case offset_fcr:
      break;
    case offset_lcr:
      break;
    case offset_mcr:
      break;
    case offset_spr:
      break;
    default:
      std::printf("[UART] Warning, invalid address offset 0x%lx for write\n",
                  static_cast<uint64_t>(offset));
      std::exit(EXIT_FAILURE);
      break;
    }
  }

  auto reset() -> void {
    rbr_ = rbr_reset_value; // R
    thr_ = thr_reset_value; // W
    ier_ = ier_reset_value; // R/W
    isr_ = isr_reset_value; // R
    fcr_ = fcr_reset_value; // W
    lcr_ = lcr_reset_value; // R/W
    mcr_ = mcr_reset_value; // R/W
    lsr_ = lsr_reset_value; // R
    msr_ = msr_reset_value; // R
    spr_ = spr_reset_value; // R/W
  }

  auto set_baudrate(speed_t new_baudrate) -> bool { return true; }
};