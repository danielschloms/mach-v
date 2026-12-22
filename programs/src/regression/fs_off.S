// Floating-point instructions are illegal while mstatus.FS is off. Open bug
// (TASKS T5.2): FS is not checked.

#include "test.h"

#define MSTATUS_FS 0x6000
#define CAUSE_ILLEGAL 2

  .option arch, +f

START
  la t0, .Lhandler
  csrw mtvec, t0

  CASE_BEGIN(1)
  li t0, MSTATUS_FS
  csrc mstatus, t0
  fadd.s ft0, ft1, ft2
  FAIL(1)

  .balign 4
.Lhandler:
  csrr a0, mcause
  CHECK(a0, CAUSE_ILLEGAL, 2)
  CASE_END(1)

  PASS
