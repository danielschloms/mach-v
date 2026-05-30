#include <stddef.h>
#include <stdint.h>
#undef memset
void memset(char *s, char c, size_t n) {
  for (size_t i = 0; i < n; i++) {
    s[i] = c;
  }
}