#include "stdio.h"

int main(void);

void _start(void) { int a = main(); }

int main(void) {
  printf("Hello World from Toy-V!\n");
  return 0;
}