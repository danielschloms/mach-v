#pragma once

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <periphery/memory_mapped_device.hpp>
#include <raylib.h>
#include <vector>

using RGBA8Pixel = uint32_t;

template <int width, int height> class SimpleVideo : public MemoryMappedDevice {
private:
  size_t buffer_position_ = 0;
  std::array<RGBA8Pixel, width * height> framebuffer_{0};
  Texture2D tex_;
  Image img_;
  int width_;
  int height_;
  size_t dma_wr_bytes_ = 0;

public:
  SimpleVideo(reg_t const base_address, char const *name)
      : MemoryMappedDevice(base_address, 0x1000, name) {
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(width * 2, height * 2, name);
    img_ = Image{.data = framebuffer_.data(),
                 .width = width,
                 .height = height,
                 .mipmaps = 1,
                 .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    tex_ = LoadTextureFromImage(img_);
  }

  auto read(reg_t const offset, void *dest, size_t const n_bytes)
      -> bool override {
    (void)offset;
    (void)dest;
    (void)n_bytes;
    return true;
  }

  auto write(reg_t const offset, void const *src, size_t const n_bytes)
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
      buffer_position_ += std::max(wr_bytes >> 2, 1lu);
      return true;
    }
    case 1:
      // Update
      {
        UpdateTexture(tex_, framebuffer_.data());
        BeginDrawing();
        DrawTextureEx(tex_, Vector2{0, 0}, 0, 2.0f, WHITE);
        EndDrawing();
      }
      buffer_position_ = 0;
      return true;
    case 2:
      // Reset buffer position
      buffer_position_ = 0;
      return true;
    case 3: {
      // Clear
      ClearBackground(BLACK);
      return true;
    }
    case 4:
      // Set # of bytes to write (multi write)
      dma_wr_bytes_ = 0;
      std::memcpy(&dma_wr_bytes_, src,
                  std::min(sizeof(dma_wr_bytes_), n_bytes));
      return true;
    case 5:
      // Multi write to framebuffer
      dma_wr_bytes_ =
          std::min(dma_wr_bytes_, framebuffer_.size() - buffer_position_);
      std::memcpy(framebuffer_.data() + buffer_position_, src, dma_wr_bytes_);
      return true;
    default:
      return false;
    }
  }
};