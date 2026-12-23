// mret sets mstatus: MIE <- MPIE, MPIE <- 1, MPP <- U (M if U-mode is not
// supported, as in Mach-V). Only the interpreter updated mstatus; compiled code
// just jumped to mepc (_jit). Neither set MPIE and MPP.

#include "test.h"

#define MIE 0x8
#define MPIE 0x80
#define MPP 0x1800
#define FS 0x6000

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

  CASE_BEGIN(4)
  // MIE = 1, MPIE = 0, MPP = 0
  li t0, MPIE | MPP
  csrc mstatus, t0
  li t0, MIE
  csrs mstatus, t0
  la t0, .Lafter_clear
  csrw mepc, t0
  mret
  FAIL(4)
.Lafter_clear:
  csrr a0, mstatus
  andi a1, a0, MIE
  CHECK(a1, 0, 5)
  andi a1, a0, MPIE
  CHECK(a1, MPIE, 6)
  li t0, MPP
  and a1, a0, t0
  CHECK(a1, MPP, 7)
  // The other bits do not change (FS was set by START)
  li t0, FS
  and a1, a0, t0
  CHECK(a1, 0x2000, 8)
  CASE_END(4)

  PASS
