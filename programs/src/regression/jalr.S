// Indirect jumps. Fixed bugs:
// - The JIT assigned rd before it read rs1 for the target: with rd == rs1,
//   jalr jumped to its own return address (first code review, item 0.1).
// - jalr, c.jalr and c.jr did not clear bit 0 of the target (item 0.2).
// Each jump target sets s10, so a jump to the wrong place is caught even if
// the code there happens to continue.

#include "test.h"

START

  // jalr with rd == rs1
  CASE_BEGIN(1)
  li s10, 0
  la ra, .Ltarget1
  jalr ra, 0(ra)
.Lreturn1:
  CHECK(s10, 1, 1)
  CASE_END(1)

  // jalr with rd == rs1 and an offset
  CASE_BEGIN(2)
  li s10, 0
  la a0, .Ltarget2
  addi a0, a0, -8
  jalr a0, 8(a0)
.Lreturn2:
  CHECK(s10, 1, 2)
  CASE_END(2)

  // jalr to an odd address: bit 0 is cleared
  CASE_BEGIN(3)
  li s10, 0
  la a0, .Ltarget3
  addi a0, a0, 1
  jalr ra, 0(a0)
  CHECK(s10, 1, 3)
  CASE_END(3)

  // c.jalr with rs1 == ra (it writes ra)
  CASE_BEGIN(4)
  li s10, 0
  la ra, .Ltarget4
  .option push
  .option rvc
  c.jalr ra
  .option pop
  CHECK(s10, 1, 4)
  CASE_END(4)

  // c.jr to an odd address
  CASE_BEGIN(5)
  li s10, 0
  la a0, .Ltarget5
  addi a0, a0, 1
  la ra, .Lreturn5
  .option push
  .option rvc
  c.jr a0
  .option pop
  FAIL(5)
.Lreturn5:
  CHECK(s10, 1, 5)
  CASE_END(5)

  PASS

// The targets check the return address and go back
.Ltarget1:
  li s10, 1
  la t3, .Lreturn1
  CHECK_REG(ra, t3, 11)
  ret

.Ltarget2:
  li s10, 1
  la t3, .Lreturn2
  CHECK_REG(a0, t3, 12)
  jr a0

  .balign 4
.Ltarget3:
  li s10, 1
  ret

  .balign 4
.Ltarget4:
  li s10, 1
  ret

  .balign 4
.Ltarget5:
  li s10, 1
  ret
