// A load into x0 still reads, as reading a device can have side effects. Was:
// compiled code left out the load. The tohost device prints a warning for each
// read; CMakeLists.txt gives the number of reads.

#include "test.h"

START
  CASE_BEGIN(1)
  li a0, TOHOST
  lb x0, 0(a0)
  lbu x0, 0(a0)
  lh x0, 0(a0)
  lhu x0, 0(a0)
  lw x0, 0(a0)
#if __riscv_xlen == 64
  lwu x0, 0(a0)
  ld x0, 0(a0)
#endif
  mv a1, x0
  CHECK(a1, 0, 1)
  CASE_END(1)

  // Memory: no effect, x0 stays 0
  CASE_BEGIN(2)
  la a0, value
  lw x0, 0(a0)
  mv a1, x0
  CHECK(a1, 0, 2)
  CASE_END(2)
  PASS

  .data
  .balign 8
value:
  .dword -1
