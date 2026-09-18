#include <stddef.h>
#include <stdio.h>
int main() {
  int value = 0;
  for (size_t l1 = 0; l1 < 100; l1++) {
    for (size_t l2 = 0; l2 < 100; l2++) {
      int a = l1 + l2;
      int b = l1 - l2;
      int c = l1 * l2;
      int d = l1 / l2;
      int e = l1 % l2;
      int f = l1 << l2;
      int g = l1 >> l2;
      value += a + b + c + d + e + f + g;
    }
  }
  return value;
}
