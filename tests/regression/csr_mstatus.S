// mstatus only takes legal values: MPP is always machine mode, the only
// privilege level, and the fields of the other levels are 0. It kept every
// value that was written, so other privilege levels seemed to exist. mret has to
// leave MPP at machine mode as well.

#include "test.h"

#define MIE 0x8
#define MPIE 0x80
#define VS 0x600
#define MPP 0x1800
#define FS 0x6000

// a1 = mstatus without SD (the highest bit), a2 = SD
.macro READ_MSTATUS
  csrr a1, mstatus
  srli a2, a1, __riscv_xlen - 1
  slli a1, a1, 1
  srli a1, a1, 1
.endm

START

  // All bits written: only the implemented fields are set, SD as FS and VS are
  // dirty
  CASE_BEGIN(1)
  li t0, -1
  csrw mstatus, t0
  READ_MSTATUS
  CHECK(a1, MIE | MPIE | VS | MPP | FS, 1)
  CHECK(a2, 1, 2)
  CASE_END(1)

  // All bits cleared: MPP stays
  CASE_BEGIN(2)
  csrw mstatus, zero
  csrr a1, mstatus
  CHECK(a1, MPP, 3)
  li t0, MPP
  csrc mstatus, t0
  csrr a1, mstatus
  CHECK(a1, MPP, 4)
  CASE_END(2)

  // Supervisor mode in MPP, and SPP, MPRV, SUM, TVM
  CASE_BEGIN(3)
  li t0, 0x160900
  csrw mstatus, t0
  csrr a1, mstatus
  CHECK(a1, MPP, 5)
  CASE_END(3)

  // SD: FS dirty, only VS dirty, neither. It can not be written itself.
  CASE_BEGIN(4)
  li t0, FS
  csrw mstatus, t0
  READ_MSTATUS
  CHECK(a2, 1, 6)
  li t0, VS
  csrw mstatus, t0
  READ_MSTATUS
  CHECK(a2, 1, 7)
  csrw mstatus, zero
  li t0, 1
  slli t0, t0, __riscv_xlen - 1
  csrs mstatus, t0
  READ_MSTATUS
  CHECK(a1, MPP, 8)
  CHECK(a2, 0, 9)
  CASE_END(4)

  // mret: MIE = MPIE, MPIE = 1, MPP stays
  CASE_BEGIN(5)
  csrw mstatus, zero
  la t0, 1f
  csrw mepc, t0
  mret
1:
  csrr a1, mstatus
  CHECK(a1, MPIE | MPP, 10)
  CASE_END(5)

  // FS and VS are off or dirty: initial (1) and clean (2) become dirty
  CASE_BEGIN(6)
  li t0, 0x2200
  csrw mstatus, t0
  READ_MSTATUS
  CHECK(a1, VS | MPP | FS, 11)
  CHECK(a2, 1, 12)
  csrw mstatus, zero
  li t0, 0x4000
  csrs mstatus, t0
  READ_MSTATUS
  CHECK(a1, MPP | FS, 13)
  li t0, 0x400
  csrw mstatus, t0
  READ_MSTATUS
  CHECK(a1, VS | MPP, 14)
  CASE_END(6)

  PASS
