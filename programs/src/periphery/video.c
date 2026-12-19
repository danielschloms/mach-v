#include <stdint.h>
#include <stdio.h>

// Device addresses are 32 bit addresses, sign extended to XLEN (on RV64 in the
// highest 2 GiB, see machine::device_address() of the simulator)
#define DEVICE_ADDR(address) ((uintptr_t)(intptr_t)(int32_t)(address##u))

#define VIDEO_ADDR DEVICE_ADDR(0x80001000)
#define OFFSET_UPDATE 1
#define UPDATE_ADDR VIDEO_ADDR + OFFSET_UPDATE
#define OFFSET_RESET 1
#define RED 0xFF0000FF
#define GREEN 0xFF00FF00
#define BLUE 0xFFFF0000
#define ITERATIONS 10000
#define HEIGHT 32
#define WIDTH 64
#define RGB(value) (uint32_t)value

uint32_t next(uint32_t color) {
  switch (color) {
  case RED:
    return GREEN;
  case GREEN:
    return BLUE;
  case BLUE:
    return RED;
  default:
    return 0xFAFAFAFA;
  }
}

int main() {
  uint32_t color1 = RED;
  uint32_t color2 = GREEN;
  while (true) {
    for (unsigned i = 0; i < ITERATIONS; i++) {
      for (unsigned row = 0; row < HEIGHT; row++) {
        for (unsigned c1 = 0; c1 < WIDTH - 2 * row; c1++) {
          *((volatile uint32_t *)VIDEO_ADDR) = color1;
        }
        for (unsigned c2 = 0; c2 < 2 * row; c2++) {
          *((volatile uint32_t *)VIDEO_ADDR) = color2;
        }
      }
      *((volatile uint32_t *)(UPDATE_ADDR)) = 1;
    }
    color1 = next(color1);
    color2 = next(color2);
  }
}