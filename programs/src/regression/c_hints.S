// Compressed HINTs: x0 as the destination or an operand of 0, without an
// effect. Unlike the reserved encodings next to them (illegal_zero,
// illegal_c_jr), they are legal and must be executed. As .2byte, since
// assemblers do not accept all of them.

#include "test.h"

START
  CASE_BEGIN(1)
  li a0, -5
  .2byte 0x4005 // c.li x0, 1
  .2byte 0x6005 // c.lui x0, 1
  .2byte 0x0006 // c.slli x0, 1
  .2byte 0x802a // c.mv x0, a0
  .2byte 0x902a // c.add x0, a0
  .2byte 0x0005 // c.nop 1
  .2byte 0x0501 // c.addi a0, 0
  .2byte 0x0502 // c.slli a0, 0
  .2byte 0x8101 // c.srli a0, 0
  .2byte 0x8501 // c.srai a0, 0
  CHECK(a0, -5, 1)
  CHECK(x0, 0, 2)
  CASE_END(1)
  PASS
