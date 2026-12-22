// A tohost exit printed no statistics. A compiled loop, then the exit store,
// which runs once and is interpreted: the reported instruction count must be
// exact in both simulators.

#include "test.h"

  .text
  .option norelax
  .globl _start
_start:
  la t0, buffer        // 2 instructions
  li t5, TOHOST
  li t6, 1
  li s0, 100
  nop
  nop
  nop
  nop
1:                     // 100 * 3 instructions
  sw t6, 0(t0)
  addi s0, s0, -1
  bnez s0, 1b
  nop
  nop
  sw t6, 0(t5)         // 12 instructions outside of the loop
2:
  j 2b

  .data
  .balign 16
buffer:
  .word 0
