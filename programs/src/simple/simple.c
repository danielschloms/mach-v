#include <stddef.h>
#include <stdio.h>
int main() {
  int value = 0;
  for (size_t j = 0; j < 10000; j++) {
    for (size_t i = 0; i < 1000; i++) {
      int s = i * 3;
      value = value + s * j;
      value -= (j / 3);
      value |= (value - 1);
      value++;
      value /= 1300 - i;
    }
    if (j % 2) {
      value = value + 10;
    }
  }
  // printf("Hello %i\n", value);
  return 0;
}
