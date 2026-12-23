// A misaligned AMO traps, with a misaligned or an access fault exception, and
// does not write memory (misaligned loads and stores are allowed). Open bug
// (TASKS T5.1): it is executed like an aligned one.

#include "test.h"

#define CAUSE_STORE_MISALIGNED 6
#define CAUSE_STORE_ACCESS 7

  .option arch, +a

START
  la t0, .Lhandler
  csrw mtvec, t0

  CASE_BEGIN(1)
  la a0, value + 1
  li a1, 1
  amoadd.w a2, a1, (a0)
  FAIL(1)

  .balign 4
.Lhandler:
  csrr a0, mcause
  li a1, CAUSE_STORE_ACCESS
  beq a0, a1, 1f
  CHECK(a0, CAUSE_STORE_MISALIGNED, 2)
1:
  la a0, value
  lw a1, 0(a0)
  CHECK(a1, 0x11223344, 3)
  CASE_END(1)

  PASS

  .data
  .balign 8
value:
  .word 0x11223344, 0
