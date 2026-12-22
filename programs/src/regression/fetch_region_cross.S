// A 32-bit instruction whose upper half is not executable must fault: the
// lower half of "jr ra" is in the last 2 bytes of ROM (see CMakeLists.txt), the
// upper half (0) in the first 2 bytes of RAM. Goes with fetch_region_end: the
// upper half may only be left out for compressed instructions. Registered with
// WILL_FAIL.

#include "test.h"

#define RAM_START 0x100000

START
  li t0, RAM_START
  sh zero, 0(t0)
  call romend_function
  // If it was executed, exit with 0, which WILL_FAIL does not accept
  PASS

  .section .romend, "ax"
romend_function:
  .half 0x8067
