// Sign operations (fsgnj, fsgnjn, fsgnjx) in compiled code: for single
// precision, an operand that is not NaN-boxed counts as the canonical NaN, and
// the result is NaN-boxed. rd may be one of the operands.

#include "test.h"

// Fail with code n unless f register reg contains high:low
#define CHECK_F(reg, high, low, n)                                             \
  fsd reg, 0(s1);                                                              \
  lw a0, 0(s1);                                                                \
  CHECK(a0, low, n);                                                           \
  lw a0, 4(s1);                                                                \
  CHECK(a0, high, n)

START
  la s0, values
  la s1, buffer

  // Single precision, NaN-boxed: 1.5 and -0.0
  CASE_BEGIN(1)
  fld fa0, 0(s0)
  fld fa1, 8(s0)
  fsgnj.s fa2, fa0, fa1
  CHECK_F(fa2, -1, -0x40400000, 1)
  fsgnjn.s fa2, fa0, fa1
  CHECK_F(fa2, -1, 0x3fc00000, 2)
  fsgnjx.s fa2, fa0, fa1
  CHECK_F(fa2, -1, -0x40400000, 3)
  fneg.s fa0, fa0
  CHECK_F(fa0, -1, -0x40400000, 4)
  fsgnjx.s fa2, fa0, fa1
  CHECK_F(fa2, -1, 0x3fc00000, 5)
  fabs.s fa0, fa0
  CHECK_F(fa0, -1, 0x3fc00000, 6)
  fsgnj.s fa1, fa0, fa1
  CHECK_F(fa1, -1, -0x40400000, 7)
  CASE_END(1)

  // fa3 differs from a NaN-boxed -1.5 in one bit, fa4 is the double -1.5
  CASE_BEGIN(2)
  fld fa1, 8(s0)
  fld fa3, 16(s0)
  fld fa4, 24(s0)
  fmv.s fa2, fa3
  CHECK_F(fa2, -1, 0x7fc00000, 8)
  fneg.s fa2, fa4
  CHECK_F(fa2, -1, -0x400000, 9)
  fsgnj.s fa2, fa3, fa1
  CHECK_F(fa2, -1, -0x400000, 10)
  // The sign of the canonical NaN, not the one of the low word
  fsgnj.s fa2, fa1, fa3
  CHECK_F(fa2, -1, 0, 11)
  fsgnjn.s fa2, fa1, fa3
  CHECK_F(fa2, -1, -0x80000000, 12)
  fsgnjx.s fa2, fa1, fa3
  CHECK_F(fa2, -1, -0x80000000, 13)
  CASE_END(2)

  // Double precision: any bits, no NaN is changed
  CASE_BEGIN(3)
  fld fa0, 0(s0)
  fld fa4, 24(s0)
  fmv.d fa2, fa0
  CHECK_F(fa2, -1, 0x3fc00000, 14)
  fabs.d fa2, fa4
  CHECK_F(fa2, 0x3ff80000, 1, 15)
  fneg.d fa2, fa4
  CHECK_F(fa2, 0x3ff80000, 1, 16)
  fsgnj.d fa2, fa2, fa4
  CHECK_F(fa2, -0x40080000, 1, 17)
  fsgnjn.d fa2, fa4, fa0
  CHECK_F(fa2, 0x3ff80000, 1, 18)
  fsgnjx.d fa4, fa4, fa0
  CHECK_F(fa4, 0x3ff80000, 1, 19)
  CASE_END(3)

  PASS

  .data
  .balign 8
values:
  .word 0x3fc00000, 0xffffffff
  .word 0x80000000, 0xffffffff
  .word 0xbfc00000, 0xfffffffe
  .word 0x00000001, 0xbff80000
buffer:
  .dword 0
