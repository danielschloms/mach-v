// Moves between x and f registers in compiled code: they copy bits, NaN-box
// them (fmv.w.x) or sign-extend them on RV64 (fmv.x.w), accept values that are
// not NaN-boxed, and leave x0 alone.

#include "test.h"

START
  la s0, value
  la s1, buffer

  // Not NaN-boxed: fmv.x.w still returns the low bits
  CASE_BEGIN(1)
  fld fa0, 0(s0)
  fmv.x.w a0, fa0
  CHECK(a0, -0x7edcba99, 1)     // 0x81234567, sign-extended on RV64
  fmv.x.w zero, fa0
  CHECK(zero, 0, 2)
  CASE_END(1)

  // The value changes in every iteration, as x registers are cached
  CASE_BEGIN(2)
  addi s2, s11, 0x700
  fmv.w.x fa1, s2
  addi s2, s2, 1
  fmv.x.w a1, fa1
  addi a1, a1, 1
  CHECK_REG(a1, s2, 3)
  fsd fa1, 0(s1)
  lw a0, 4(s1)
  CHECK(a0, -1, 4)
  fmv.w.x fa1, zero
  fmv.x.w a0, fa1
  CHECK(a0, 0, 5)
  CASE_END(2)

#if XLEN == 64
  CASE_BEGIN(3)
  ld a2, 0(s0)
  fmv.d.x fa2, a2
  fsd fa2, 0(s1)
  ld a0, 0(s1)
  CHECK_REG(a0, a2, 6)
  fmv.x.d a0, fa2
  CHECK_REG(a0, a2, 7)
  // Only the low half of an x register is moved
  fmv.w.x fa2, a2
  fmv.x.d a0, fa2
  CHECK(a0, 0xffffffff81234567, 8)
  fmv.x.d zero, fa2
  CHECK(zero, 0, 9)
  CASE_END(3)
#endif

  PASS

  .data
  .balign 8
value:
  .word 0x81234567, 0x55667788
buffer:
  .dword 0
