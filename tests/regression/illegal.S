// Illegal instructions and reserved encodings trap, with the address of the
// instruction in mepc and the instruction in mtval (only the lower half of a
// compressed one). They are not executed, so they do not count
// (INSTRUCTIONS). Before that, they ended the simulation, and earlier, the
// simulator hung or executed them as another instruction.

#include "test.h"

#define CAUSE_ILLEGAL 2

// Execute an illegal instruction and expect a trap. directive: .4byte, or
// .2byte for a compressed one
#define ILLEGAL(directive, encoding)                                           \
  la s0, 1f;                                                                   \
  li s1, encoding;                                                             \
  la s2, 2f;                                                                   \
  1 : directive encoding;                                                      \
  2:

START
  la t0, .Lhandler
  csrw mtvec, t0

  // s0: the address of the instruction, s1: its encoding, s2: the address
  // behind it, s3: number of traps
  CASE_BEGIN(1)
  li s3, 0
  // No instruction
  ILLEGAL(.4byte, 0xffffffff)
  // Defined to be illegal, so that jumps into cleared memory are caught
  ILLEGAL(.2byte, 0x0000)
  // clz a0, a0 (Zbb, not supported), only differs from slli in the upper bits
  // of the immediate
  ILLEGAL(.4byte, 0x60051513)
  // Reserved: c.jr with rs1 = x0, c.lwsp with rd = x0, c.lui and c.addi16sp
  // with an immediate of 0
  ILLEGAL(.2byte, 0x8002)
  ILLEGAL(.2byte, 0x4002)
  ILLEGAL(.2byte, 0x6081)
  ILLEGAL(.2byte, 0x6101)
  CHECK(s3, 7, 2)
  CASE_END(1)

  PASS

  .balign 4
.Lhandler:
  csrr a0, mcause
  CHECK(a0, CAUSE_ILLEGAL, 3)
  csrr a0, mepc
  CHECK_REG(a0, s0, 4)
  csrr a0, mtval
  CHECK_REG(a0, s1, 5)
  addi s3, s3, 1
  // Return behind the instruction
  csrw mepc, s2
  mret
