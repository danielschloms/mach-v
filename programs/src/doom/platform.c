/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements platform dependent functions for `doomgeneric`.
 */

#include "doomgeneric/doomgeneric/doomgeneric.h"
#include "doomgeneric/doomgeneric/doomkeys.h"
#include <stdint.h>
#include <stdio.h>

// Device addresses are 32 bit addresses, sign extended to XLEN (on RV64 in the
// highest 2 GiB, see machine::device_address() of the simulator)
#define DEVICE_ADDR(address) ((uintptr_t)(intptr_t)(int32_t)(address##u))

#define VIDEO_ADDR DEVICE_ADDR(0x80001000)
#define VIDEO_WR (*((volatile uint32_t *)(VIDEO_ADDR)))
#define VIDEO_UPDATE (*((volatile uint32_t *)(VIDEO_ADDR + 1)))
#define VIDEO_SET_WR_BUFFER (*((volatile uint32_t *)(VIDEO_ADDR + 5)))
#define VIDEO_SET_WR_BYTES (*((volatile uint32_t *)(VIDEO_ADDR + 6)))
#define VIDEO_DMA_WR (*((volatile uint32_t *)(VIDEO_ADDR + 7)))
#define UPDATE_ADDR VIDEO_ADDR + OFFSET_UPDATE
#define HEIGHT 400
#define WIDTH 640
#define RESOLUTION (WIDTH * HEIGHT)

#define CLINT_MTIME_ADDR DEVICE_ADDR(0x90000000)
#define CLINT_TIME (*((volatile uint64_t *)CLINT_MTIME_ADDR))
#define MS 1000000

#define KB_ADDR DEVICE_ADDR(0x80002000)
#define KB_CHAR (*((volatile uint32_t *)(KB_ADDR)))

void DG_Init() {
  // Set framebuffer pointer and size in SimpleVideo
  // A 32 bit register: the memory is below 2 GiB
  VIDEO_SET_WR_BUFFER = (uint32_t)(uintptr_t)DG_ScreenBuffer;
  VIDEO_SET_WR_BYTES = RESOLUTION * sizeof(pixel_t);
}

void DG_DrawFrame() {
  VIDEO_DMA_WR = 1;
  VIDEO_UPDATE = 1;
}

void DG_SleepMs(uint32_t ms) {
  uint64_t now_ns = CLINT_TIME;
  uint64_t deadline = now_ns + ((uint64_t)ms * MS);
  while (CLINT_TIME < deadline) {
  }
}

uint32_t DG_GetTicksMs() { return CLINT_TIME / MS; }

int DG_GetKey(int *pressed, unsigned char *key) {
  uint32_t key_info = KB_CHAR;
  uint32_t changed = (key_info >> 16) & 0xFF;
  if (changed == 0){
    return 0;
  }
  uint8_t kb_key = key_info & 0xFF;
  switch (kb_key) {
  case 'w':
    *key = KEY_UPARROW;
    break;
  case 'a':
    *key = KEY_LEFTARROW;
    break;
  case 's':
    *key = KEY_DOWNARROW;
    break;
  case 'd':
    *key = KEY_RIGHTARROW;
    break;
  case '\n':
    *key = KEY_ENTER;
    break;
  case 'p':
    *key = KEY_FIRE;
    break;
  case 'o':
    *key = KEY_USE;
    break;
  case 27:
    *key = KEY_ESCAPE;
    break;
  default:
    break;
  }
  *pressed = (key_info >> 8) & 0xFF;
  return 1;
}

void DG_SetWindowTitle(const char *title) {
  // Leave window title default for now
}
