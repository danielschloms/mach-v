// Shifts. Fixed bugs:
// - Register shifts did not mask the shift amount to log2(XLEN) bits
//   (first code review, item 0.3).
// - sra/srai took unsigned operands in the JIT; GCC miscompiled them once it
//   saw across instructions (item 1.4).
// - RV64: the word shifts mask the amount to 5 bits.

#include "test.h"

START

  // Shift amounts of XLEN + 1 shift by 1
  CASE_BEGIN(1)
  li t1, XLEN + 1
  li t0, 1
  sll a0, t0, t1
  CHECK(a0, 2, 1)
  li t0, 4
  srl a0, t0, t1
  CHECK(a0, 2, 2)
  li t0, -8
  sra a0, t0, t1
  CHECK(a0, -4, 3)
  CASE_END(1)

  // Arithmetic shifts of negative values, used by a comparison and a branch
  // in the same block
  CASE_BEGIN(4)
  li t0, -8
  srai a0, t0, 2
  CHECK(a0, -2, 4)
  li t1, 3
  sra a1, t0, t1
  slt a2, a1, zero
  CHECK(a2, 1, 5)
  bgez a1, 1f
  j 2f
1:
  FAIL(6)
2:
  CASE_END(4)

#if XLEN == 64
  // Word shifts: the amount has 5 bits, the result is sign extended
  CASE_BEGIN(7)
  li t1, 33
  li t0, 1
  sllw a0, t0, t1
  CHECK(a0, 2, 7)
  li t0, 0x80000000
  srlw a0, t0, t1
  CHECK(a0, 0x40000000, 8)
  li t0, -8
  sraw a0, t0, t1
  CHECK(a0, -4, 9)
  li t0, 0x40000000
  slliw a0, t0, 1
  CHECK(a0, 0xffffffff80000000, 10)
  CASE_END(7)
#endif

  PASS
