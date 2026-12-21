// mret sets mstatus: MIE <- MPIE, MPIE <- 1, MPP <- U (M if U-mode is not
// supported). Open bug (TASKS T2.3): only the interpreter updates mstatus;
// compiled code just jumps to mepc. Fails with -s -t 1 (_jit).

#include "test.h"

#define MIE 0x8
#define MPIE 0x80

START

  CASE_BEGIN(1)
  // MIE = 0, MPIE = 1
  li t0, MIE
  csrc mstatus, t0
  li t0, MPIE
  csrs mstatus, t0
  la t0, .Lafter
  csrw mepc, t0
  mret
  FAIL(1)
.Lafter:
  csrr a0, mstatus
  andi a1, a0, MIE
  CHECK(a1, MIE, 2)
  andi a1, a0, MPIE
  CHECK(a1, MPIE, 3)
  // No interrupt source is enabled, but leave MIE clear again
  li t0, MIE
  csrc mstatus, t0
  CASE_END(1)

  PASS
