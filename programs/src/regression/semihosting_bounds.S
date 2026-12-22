// Semihosting calls with guest pointers outside of guest memory must fail,
// not touch host memory. Open bug (TASKS T2.4): the handlers add guest
// addresses to the host pointer of guest memory without checks, so this
// reads beyond the memory array (the simulator crashes or prints garbage).

#include "semihosting.h"

#define OUTSIDE 0x7ff00000

START

  // SYS_WRITE of a buffer outside of guest memory: not a success (0)
  li a0, SYS_WRITE
  la a1, write_outside
  SEMIHOSTING_CALL
  beqz a0, 1f
  j 2f
1:
  FAIL(1)
2:

  // A parameter block outside of guest memory
  li a0, SYS_WRITE
  li a1, OUTSIDE
  SEMIHOSTING_CALL
  beqz a0, 1f
  j 2f
1:
  FAIL(2)
2:

  PASS

  .data
  .balign REGBYTES
// fd (stdout), buffer, length
write_outside:
  FIELD 1, OUTSIDE, 64
