/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements platform dependent functions for `doomgeneric`.
 */

#include "doomgeneric/doomgeneric/doomgeneric.h"
#include <stdint.h>

#define VIDEO_ADDR 0x80001000
#define OFFSET_UPDATE 1
#define UPDATE_ADDR VIDEO_ADDR + OFFSET_UPDATE
#define HEIGHT 400
#define WIDTH 640
#define RES (WIDTH * HEIGHT)

#define CLINT_MTIME_ADDR 0x90000000
#define CLINT_TIME (*((volatile uint64_t *)CLINT_MTIME_ADDR))
#define MS 1000000

void DG_Init() {
  // Currently already done by creating a "SimpleVideo" memory-mapped device
}

void DG_DrawFrame() {
  // Slow
  // TODO: implement full buffer copying in SimpleVideo
  for (unsigned i = 0; i < RES; ++i) {
    *((volatile uint32_t *)VIDEO_ADDR) = DG_ScreenBuffer[i];
  }
  *((volatile uint32_t *)(UPDATE_ADDR)) = 1;
}

void DG_SleepMs(uint32_t ms) {
  uint64_t now_ns = CLINT_TIME;
  uint64_t deadline = now_ns + ((uint64_t)ms * MS);
  while (CLINT_TIME < deadline) {
  }
}

uint32_t DG_GetTicksMs() { return CLINT_TIME / MS; }

int DG_GetKey(int *pressed, unsigned char *key) {
  // No keys for now
  return 0;
}

void DG_SetWindowTitle(const char *title) {
  // Leave window title default for now
}
