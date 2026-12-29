/**
 * @file
 * @author Daniel Schloms
 * @brief Memory mapped framebuffer, shown in a raylib window.
 */

#pragma once

#include "mmu/mmu.hpp"
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <isa/traits.hpp>
#include <periphery/memory_mapped_device.hpp>
#include <raylib.h>

using RGBA8Pixel = uint32_t; ///< One framebuffer pixel

/**
 * @brief A @a width x @a height RGBA8 framebuffer, shown scaled by 2 in a
 * raylib window.
 *
 * Writes to its register offsets: 0 write pixels at the buffer position,
 * 1 show the frame (and reset the position), 2 reset the position, 3 set the
 * position, 4 clear, 5 set the DMA source address, 6 set the DMA byte count,
 * 7 DMA copy from guest memory. Reads return nothing.
 */
template <int width, int height> class SimpleVideo : public MemoryMappedDevice {
private:
  size_t buffer_position_ = 0;
  Texture2D tex_{};
  Image img_{};
  isa::addr_t dma_wr_bytes_ = 0;
  isa::addr_t dma_buffer_src_ = 0;
  uint8_t *memory_ = MMU::get_memory_pointer();
  std::array<RGBA8Pixel, static_cast<std::size_t>(width) * height>
      framebuffer_{};

public:
  /// Open the window, titled @a name
  SimpleVideo(isa::addr_t const base_address, char const *name)
      : MemoryMappedDevice(base_address, 0x1000, name) {
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(width * 2, height * 2, name);
    img_ = Image{
        .data = framebuffer_.data(),
        .width = width,
        .height = height,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
    };
    tex_ = LoadTextureFromImage(img_);
  }

  auto read(isa::addr_t const offset, void *dest, size_t const n_bytes)
      -> bool override {
    (void)offset;
    (void)dest;
    (void)n_bytes;
    return true;
  }

  auto write(isa::addr_t const offset, void const *src, size_t const n_bytes)
      -> bool override {
    switch (offset) {
    case 0: {
      // Single write to framebuffer
      auto const wr_bytes =
          std::min((framebuffer_.size() - buffer_position_) << 2, n_bytes);
      if (wr_bytes == 0) {
        return false;
      }
      std::memcpy(framebuffer_.data() + buffer_position_, src, wr_bytes);
      buffer_position_ += std::max(wr_bytes >> 2, 1LU);
      return true;
    }
    case 1:
      // Update
      {
        UpdateTexture(tex_, framebuffer_.data());
        BeginDrawing();
        DrawTextureEx(tex_, Vector2{.x = 0, .y = 0}, 0, 2.0F, WHITE);
        EndDrawing();
      }
      buffer_position_ = 0;
      return true;
    case 2:
      // Reset buffer position
      buffer_position_ = 0;
      return true;
    case 3:
      // Set buffer position
      buffer_position_ = 0;
      std::memcpy(&buffer_position_, src,
                  std::min(sizeof(buffer_position_), n_bytes));
      return true;
    case 4: {
      // Clear
      ClearBackground(BLACK);
      return true;
    }
    case 5:
      // Set buffer address
      dma_buffer_src_ = 0;
      std::memcpy(&dma_buffer_src_, src,
                  std::min(sizeof(dma_buffer_src_), n_bytes));
      return true;
    case 6:
      // Set # of bytes to write (multi write)
      dma_wr_bytes_ = 0;
      std::memcpy(&dma_wr_bytes_, src,
                  std::min(sizeof(dma_wr_bytes_), n_bytes));
      return true;
    case 7: {
      // DMA write to framebuffer
      auto const bytes_to_write = std::min(
          static_cast<size_t>(dma_wr_bytes_),
          (framebuffer_.size() - buffer_position_) * sizeof(framebuffer_[0]));
      std::memcpy(framebuffer_.data() + buffer_position_,
                  memory_ + dma_buffer_src_, bytes_to_write);
      buffer_position_ += bytes_to_write;
      return true;
    }
    default:
      return false;
    }
  }
};