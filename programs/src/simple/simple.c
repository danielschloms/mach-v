#include <stddef.h>
int main() {
  int value = 0;
  for (size_t i = 0; i < 10; i++) {
    value = value + i * 3;
    value--;
    value |= (value - 1);
  }
  // printf("Hello\n");
  return 0;
}
