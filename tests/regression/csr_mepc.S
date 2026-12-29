// The lowest bit of mepc is always 0. Every written value was kept, so that mret
// could jump to an odd address, into the middle of an instruction.

#include "test.h"

START
  la s0, .Ltarget
  addi s1, s0, 1

  CASE_BEGIN(1)
  // All ways to set the bit
  csrw mepc, s1
  csrr a0, mepc
  CHECK_REG(a0, s0, 1)
  csrsi mepc, 1
  csrr a0, mepc
  CHECK_REG(a0, s0, 2)
  csrwi mepc, 3
  csrr a0, mepc
  CHECK(a0, 2, 3)
  // The other bits are kept
  li a1, -1
  csrw mepc, a1
  csrr a0, mepc
  CHECK(a0, -2, 4)

  csrw mepc, s1
  mret
  FAIL(5)
  .balign 4
.Ltarget:
  CASE_END(1)

  PASS
