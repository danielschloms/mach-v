/**
 * @file
 * @author Daniel Schloms
 * @brief Core-local interruptor (CLINT): mtime and mtimecmp as a memory
 * mapped device.
 */

#pragma once

#include <algorithm>
#include <architecture/riscv.hpp>
#include <array>
#include <chrono>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <periphery/memory_mapped_device.hpp>

template <unsigned long nHarts> class Clint : public MemoryMappedDevice {
private:
  std::chrono::steady_clock::time_point const start_time_ =
      std::chrono::steady_clock::now();
  std::array<uint64_t, nHarts> mtimecmp_{0};
  std::array<reg_t *, nHarts> mie_ptr_;
  std::array<reg_t *, nHarts> mip_ptr_;

public:
  Clint(reg_t const base_address, char const *name,
        std::array<CPU *, nHarts> &cpus)
      : MemoryMappedDevice(base_address, sizeof(uint64_t) * (nHarts + 1),
                           name) {
    for (size_t i = 0; i < nHarts; ++i) {
      mie_ptr_[i] = &cpus[i]->csrs[mie];
      mip_ptr_[i] = &cpus[i]->csrs[mip];
    }
  }

  auto update() {
    // Go through all mtimecmp values and set mtip bits where applicable
    auto const mtime = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start_time_)
            .count());
    for (size_t i = 0; i < nHarts; ++i) {
      auto const mtie = ((*mie_ptr_[i]) & (1U << mti)) > 0;
      auto const interrupt = (mtime >= mtimecmp_[i]) && mtie;
      if (interrupt) {
        // std::printf("Interrupt\n");
      }
      *(mip_ptr_[i]) |= static_cast<reg_t>(interrupt) << mti;
    }
  }

  virtual auto read(reg_t const offset, void *dest, size_t const n_bytes)
      -> bool {
    if (offset % sizeof(reg_t)) {
      return false;
    }
    auto const reg = offset / sizeof(uint64_t);
    if (reg > nHarts) {
      // mtimecmp register for hart i is i+1
      // 1 hart ... can read register 0 or 1
      return false;
    }
    auto const half = offset % sizeof(uint64_t);

    if (reg == 0) {
      auto const mtime = static_cast<uint64_t>(
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now() - start_time_)
              .count());
      if (!half) {
        // Read lower bytes, or all on RV64
        std::memcpy(dest, &mtime, std::min(n_bytes, sizeof(reg_t)));
      } else {
        // Read upper bytes
        auto const mtime_upper = mtime >> 32;
        std::memcpy(dest, &mtime_upper, std::min(n_bytes, 4UL));
      }
    } else {
      if (!half) {
        // Read lower bytes, or all on RV64
        std::memcpy(dest, &(mtimecmp_[reg - 1]),
                    std::min(n_bytes, sizeof(reg_t)));
      } else {
        // Read upper bytes
        auto const mtimecmp_upper = mtimecmp_[reg - 1] >> 32;
        std::memcpy(dest, &mtimecmp_upper, std::min(n_bytes, 4UL));
      }
    }

    return true;
  }

  virtual auto write(reg_t const offset, void const *src, size_t const n_bytes)
      -> bool {
    if (offset % sizeof(reg_t)) {
      return false;
    }
    auto const reg = offset / sizeof(uint64_t);
    if (reg > nHarts) {
      // mtimecmp register for hart i is i+1
      // 1 hart ... can write to register 0 or 1
      return false;
    }
    auto const half = offset % sizeof(uint64_t);

    if (reg == 0) {
      return false;
    } else {
      if (!half) {
        // Write lower bytes, or all on RV64
        uint64_t val = 0;
        std::memcpy(&val, src, std::min(n_bytes, sizeof(reg_t)));
        if (n_bytes > 4UL) {
          mtimecmp_[reg - 1] = 0;
        } else {
          mtimecmp_[reg - 1] &= 0xFFFFFFFF_u64 << 32;
        }
        mtimecmp_[reg - 1] |= val;
      } else {
        // Write upper bytes
        uint64_t val = 0;
        std::memcpy(&val, src, std::min(n_bytes, 4UL));
        mtimecmp_[reg - 1] &= 0xFFFFFFFF;
        mtimecmp_[reg - 1] |= (val << 32);
      }
    }

    return true;
  }
};