// Floating-point loop, to measure the speed of the F and D instructions of the
// simulator (embench-iot has hardly any). CMakeLists.txt builds one program per
// kind of operation and type, and gives the expected result.

#include <stdio.h>
#include <tgmath.h>

#define LENGTH 1024

#if defined(ARITH)
#define STEP(s, a, b) (((s) + (a)) * (b) - (a))
#elif defined(DIVSQRT)
#define STEP(s, a, b) sqrt((a) / ((s) * (b)))
#elif defined(FMA)
#define STEP(s, a, b) fma(s, b, a)
#endif

static TYPE a[LENGTH];
static TYPE b[LENGTH];

// Not inlined, so that the compiler can't merge the repetitions
__attribute__((noinline)) static TYPE loop(void) {
  TYPE s = 1;
  for (int i = 0; i < LENGTH; i++) {
    s = STEP(s, a[i], b[i]);
  }
  return s;
}

int main(void) {
  // Ordinary numbers: a from 1 to 2, b from 0.5 to 1
  for (int i = 0; i < LENGTH; i++) {
    a[i] = 1 + (TYPE)i / 1021;
    b[i] = 1 / a[i];
  }

  volatile TYPE result = 0;
  for (int i = 0; i < REPETITIONS; i++) {
    result = loop();
  }
  printf("Result: %a, expected: %a\n", (double)result, (double)EXPECTED);
  return result == EXPECTED ? 0 : 1;
}
