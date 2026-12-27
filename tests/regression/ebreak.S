// ebreak and c.ebreak without both semihosting NOPs around them are breakpoint
// traps, with the address of the instruction in mepc and mtval. They were
// ignored, and before that, compiled code skipped them, so its instruction
// count was too low (_jit, checked with INSTRUCTIONS). A c.ebreak between both
// NOPs was a semihosting call, which needs 3 instructions of 32 bits.

#include "test.h"

#define CAUSE_BREAKPOINT 3

  .option norvc
START
  la t0, .Lhandler
  csrw mtvec, t0

  // s0: the address of the breakpoint, s1: its length, s2: number of traps
  CASE_BEGIN(1)
  li s2, 0
  la s0, .Lplain
  li s1, 4
.Lplain:
  ebreak

  la s0, .Lcompressed
  li s1, 2
  .option push
  .option rvc
.Lcompressed:
  c.ebreak
  c.nop
  .option pop

  // Only one of the semihosting NOPs
  la s0, .Lentry_only
  li s1, 4
  slli x0, x0, 0x1f
.Lentry_only:
  ebreak
  nop
  la s0, .Lexit_only
.Lexit_only:
  ebreak
  srai x0, x0, 7

  // Both, but compressed. As a semihosting call, SYS_ERRNO: no parameters
  la s0, .Lcompressed_call
  li s1, 2
  li a0, 0x13
  slli x0, x0, 0x1f
  .option push
  .option rvc
.Lcompressed_call:
  c.ebreak
  .option norvc
  srai x0, x0, 7
  .option rvc
  c.nop
  .option pop
  CHECK(s2, 5, 2)
  CASE_END(1)

  PASS

  .balign 4
.Lhandler:
  csrr a0, mcause
  CHECK(a0, CAUSE_BREAKPOINT, 3)
  csrr a0, mepc
  CHECK_REG(a0, s0, 4)
  csrr a0, mtval
  CHECK_REG(a0, s0, 5)
  addi s2, s2, 1
  // Return behind the breakpoint
  add a0, s0, s1
  csrw mepc, a0
  mret
