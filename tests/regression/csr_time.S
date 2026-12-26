// time increases and never goes back. It was always 0. How fast it runs is not
// tested, as it follows the clock of the host.

#include "test.h"

START

  // It changes at some point (a tick is 100 ns), to a larger value
  CASE_BEGIN(1)
  li a2, 1000000
  csrr a0, time
1:
  csrr a1, time
  bne a1, a0, 2f
  addi a2, a2, -1
  bnez a2, 1b
  FAIL(1)
2:
  bgtu a1, a0, 3f
  FAIL(2)
3:
  CASE_END(1)

  // It does not go back
  CASE_BEGIN(2)
  li a2, 1000
  csrr a0, time
1:
  csrr a1, time
  bgeu a1, a0, 2f
  FAIL(3)
2:
  mv a0, a1
  addi a2, a2, -1
  bnez a2, 1b
  CASE_END(2)

#if __riscv_xlen == 32
  // The upper half: 0 in the first 7 minutes
  CASE_BEGIN(3)
  li a0, 1234
  csrr a0, timeh
  CHECK(a0, 0, 4)
  CASE_END(3)
#endif

  PASS
