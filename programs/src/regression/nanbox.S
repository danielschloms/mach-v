// Single-precision values in the 64-bit FP registers are NaN-boxed (fixed
// with the D extension): flw and fmv.w.x set the upper 32 bits to ones,
// which fsd makes visible.

#include "test.h"

START

  CASE_BEGIN(1)
  la t0, one
  la t1, out
  flw ft0, 0(t0)
  fsd ft0, 0(t1)
  lw a0, 0(t1)
  CHECK(a0, 0x3f800000, 1)
  lw a0, 4(t1)
  CHECK(a0, -1, 2)
  CASE_END(1)

  CASE_BEGIN(3)
  la t1, out
  li t0, 0x40000000
  fmv.w.x ft1, t0
  fsd ft1, 0(t1)
  lw a0, 0(t1)
  CHECK(a0, 0x40000000, 3)
  lw a0, 4(t1)
  CHECK(a0, -1, 4)
  CASE_END(3)

  PASS

  .data
  .balign 8
one:
  .float 1.0
  .balign 8
out:
  .dword 0
