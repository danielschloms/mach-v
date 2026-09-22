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
#include <cstring>
#include <mmu/memory_mapped_device.hpp>
#include <periphery/uart/host_tty.hpp>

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

inline constexpr auto device_size = 8;

class Uart_16550 : public MemoryMappedDevice {

private:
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

  HostTTY host_tty_;

public:
  Uart_16550(reg_t const base_address, char const *name, const char *tty_path)
      : MemoryMappedDevice(base_address, device_size, name),
        host_tty_(tty_path, Baudrate::baud_115200) {
    std::printf("[Uart_16550] Creating UART at address 0x%08lx",
                static_cast<uint64_t>(base_address));
  }

  auto read(reg_t const offset, void *dest,
            size_t const n_bytes) -> bool override {

    if (n_bytes != 1) {
      std::printf("[Uart_16550] Warning, only bytewise reads are supported, 1 "
                  "byte will be read\n");
    }

    switch (offset) {
    case offset_rbr:
      if (host_tty_.read(&rbr_, 1) != 1) {
        rbr_ = rbr_reset_value;
      }
      std::memcpy(dest, &rbr_, 1);
      break;
    case offset_ier:
      std::memcpy(dest, &ier_, 1);
      break;
    case offset_isr:
      std::memcpy(dest, &isr_, 1);
      break;
    case offset_lcr:
      std::memcpy(dest, &lcr_, 1);
      break;
    case offset_mcr:
      std::memcpy(dest, &mcr_, 1);
      break;
    case offset_lsr:
      std::memcpy(dest, &lsr_, 1);
      break;
    case offset_msr:
      std::memcpy(dest, &msr_, 1);
      break;
    case offset_spr:
      std::memcpy(dest, &spr_, 1);
      break;
    default:
      std::printf(
          "[Uart_16550] Warning, invalid address offset 0x%lx for read\n",
          static_cast<uint64_t>(offset));
      return false;
    }
    return true;
  }

  auto write(reg_t const offset, void const *src,
             size_t const n_bytes) -> bool override {

    if (n_bytes != 1) {
      std::printf("[UART] Warning, only bytewise writes are supported, 1 "
                  "byte will be written\n");
    }

    switch (offset) {
    case offset_thr:
      std::memcpy(&thr_, src, 1);
      host_tty_.write(&thr_, 1);
      break;
    case offset_ier:
      std::memcpy(&ier_, src, 1);
      break;
    case offset_fcr:
      std::memcpy(&fcr_, src, 1);
      break;
    case offset_lcr:
      std::memcpy(&lcr_, src, 1);
      break;
    case offset_mcr:
      std::memcpy(&mcr_, src, 1);
      break;
    case offset_spr:
      std::memcpy(&spr_, src, 1);
      break;
    default:
      std::printf("[UART] Warning, invalid address offset 0x%lx for write\n",
                  static_cast<uint64_t>(offset));
      return false;
    }
    return true;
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
};