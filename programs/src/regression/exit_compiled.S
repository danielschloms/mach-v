// A tohost exit from a store in compiled code: the statistics have to be
// printed from there. The store goes to RAM in all iterations but the last,
// which writes to tohost, without a branch, so the block that runs compiled is
// the one that exits. The instruction count is not checked: compiled code
// adds it only when it leaves the block (the simulator prints a warning).

#include "test.h"

START
  la t0, buffer
  li t5, TOHOST
  li t6, 1
  li s0, 100
1:
  addi s0, s0, -1
  seqz t1, s0
  neg t1, t1
  xor t2, t0, t5
  and t2, t2, t1
  xor t2, t2, t0       // s0 == 0 ? tohost : buffer
  sw t6, 0(t2)
  j 1b

  .data
  .balign 16
buffer:
  .word 0
