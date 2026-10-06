#define VIDEO_ADDR 0x80001000
#define OFFSET_WR_BUFFER 0
#define OFFSET_UPDATE 1
#define OFFSET_RESET 1
#define RED 0xFF0000FF
#include <stdint.h>
int main() {
  while (true) {
    for (int i = 0; i < (64 * 128); i++) {
      *((uint32_t *)0x80001000) = 0xFF0000FF;
    }
    *((uint32_t *)(0x80001001)) = 1;
  }
}