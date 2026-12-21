// RV64 only. Fixed bugs from the XLEN 64 work:
// - lw (and loads from MMIO) were not sign extended to XLEN.
// - JIT immediates were uint32_t: a negative immediate lost its upper bits.
// - c.slli's shift amount bit 5 (c_nzuimm6hi) was not shifted into place.
// The device lookup that truncated addresses to 32 bits is covered by every
// test: tohost is at 0xffffffff80000000.

#include "test.h"

START

  // lw sign extends, lwu zero extends
  CASE_BEGIN(1)
  la t0, word
  lw a0, 0(t0)
  CHECK(a0, 0xffffffff80000000, 1)
  lwu a0, 0(t0)
  CHECK(a0, 0x80000000, 2)
  CASE_END(1)

  // Negative immediates are sign extended to 64 bits
  CASE_BEGIN(3)
  li t0, 0
  addi a0, t0, -1
  CHECK(a0, -1, 3)
  li t0, 0x123456789
  andi a0, t0, -16
  CHECK(a0, 0x123456780, 4)
  xori a0, t0, -1
  CHECK(a0, ~0x123456789, 5)
  li t0, 1
  slti a0, t0, -1
  CHECK(a0, 0, 6)
  sltiu a0, t0, -1
  CHECK(a0, 1, 7)
  addiw a0, t0, -2
  CHECK(a0, -1, 8)
  CASE_END(3)

  // c.slli with a shift amount over 31
  CASE_BEGIN(9)
  li a0, 1
  .option push
  .option rvc
  c.slli a0, 33
  .option pop
  CHECK(a0, 0x200000000, 9)
  CASE_END(9)

  PASS

  .data
  .balign 4
word:
  .word 0x80000000
