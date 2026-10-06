#include <cstddef>
#include <cstring>
#include <mmu/memory_mapped_device.hpp>
#include <raylib.h>

using RGBA8Pixel = uint32_t;

inline constexpr auto width = 128;
inline constexpr auto height = 64;
inline constexpr auto resolution = width * height;

class SimpleVideo : public MemoryMappedDevice {
private:
  size_t buffer_position_ = 0;
  std::array<RGBA8Pixel, resolution> framebuffer_{0};

public:
  SimpleVideo(reg_t const base_address, char const *name)
      : MemoryMappedDevice(base_address, 0x1000, name) {
    InitWindow(width * 2, height * 2, "Hello");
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
    case 0:
      // Fill dbuffer
      if (buffer_position_ + n_bytes >= framebuffer_.size()) {
        return false;
      }
      std::memcpy(framebuffer_.data(), src, n_bytes);
      return true;
    case 1:
      // Update
      {
        auto const img = Image{.data = framebuffer_.data(),
                               .width = width,
                               .height = height,
                               .mipmaps = 1,
                               .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        auto const tex = LoadTextureFromImage(img);
        UpdateTexture(tex, framebuffer_.data());
        BeginDrawing();
        ClearBackground(BLACK);
        auto const pos = Vector2{0, 0};
        DrawTextureEx(tex, pos, 0, 2.0f, WHITE);
        EndDrawing();
      }
      return true;
    case 2:
      // Reset buffer position
      buffer_position_ = 0;
      return true;
    default:
      return false;
    }
  }
};