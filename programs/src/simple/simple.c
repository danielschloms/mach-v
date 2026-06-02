#include <stddef.h>
int main() {
  int value = 0;
  for (size_t i = 0; i < 1000; i++) {
    volatile int s = i * 3;
    value = value + s;
    value--;
    value |= (value - 1);
    value++;
    volatile int r = value;
  }
  // printf("Hello\n");
  return 0;
}
