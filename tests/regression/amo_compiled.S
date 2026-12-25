// AMOs in compiled code, which are translated to an access of the memory: every
// operation, rd equal to rs1, rs2 or x0, and only the low 32 bits of rs2 for
// word AMOs.

#include "test.h"

  .option arch, +a

// Memory: old, then result = old op src. The word behind it must not change.
#define AMO(n, insn, old, src, result)                                         \
  li a1, old;                                                                  \
  sw a1, 0(a0);                                                                \
  li a2, src;                                                                  \
  insn a3, a2, (a0);                                                           \
  lw a4, 0(a0);                                                                \
  li a5, result;                                                               \
  CHECK_REG(a4, a5, n);                                                        \
  lw a5, 4(a0);                                                                \
  CHECK(a5, 0x77, n);                                                          \
  sw a1, 0(a0);                                                                \
  lw a1, 0(a0);                                                                \
  CHECK_REG(a3, a1, n)

START
  la a0, value
  CASE_BEGIN(1)
  AMO(1, amoswap.w, 5, 3, 3)
  AMO(2, amoadd.w, 0x7fffffff, 1, -0x80000000)
  AMO(3, amoxor.w, 5, 3, 6)
  AMO(4, amoand.w, 5, 3, 1)
  AMO(5, amoor.w, 5, 3, 7)
  // -5 is the smaller signed, and the larger unsigned number
  AMO(6, amomin.w, -5, 3, -5)
  AMO(7, amomin.w, 3, -5, -5)
  AMO(8, amomax.w, -5, 3, 3)
  AMO(9, amomax.w, 3, -5, 3)
  AMO(10, amominu.w, -5, 3, 3)
  AMO(11, amominu.w, 3, -5, 3)
  AMO(12, amomaxu.w, -5, 3, -5)
  AMO(13, amomaxu.w, 3, -5, -5)
  CASE_END(1)

  // rd = rs2, rd = rs1, rs1 = rs2 = rd, x0
  CASE_BEGIN(20)
  li a1, 5
  sw a1, 0(a0)
  li a2, 3
  amoadd.w a2, a2, (a0)
  CHECK(a2, 5, 20)
  mv a3, a0
  amoadd.w a3, a2, (a3)
  CHECK(a3, 8, 21)
  mv a3, a0
  amoswap.w a3, a3, (a3)
  CHECK(a3, 13, 22)
  lw a3, 0(a0)
  CHECK_REG(a3, a0, 23)
  li a1, 9
  sw a1, 0(a0)
  amoadd.w x0, a1, (a0)
  amoadd.w a3, x0, (a0)
  CHECK(a3, 18, 24)
  CASE_END(20)

#if __riscv_xlen == 64
  CASE_BEGIN(30)
  // Only the low half of rs2 counts, and rd is sign extended
  li a1, -5
  sw a1, 0(a0)
  li a2, 0x7000000000000003
  amomax.w a3, a2, (a0)
  CHECK(a3, -5, 30)
  lw a3, 0(a0)
  CHECK(a3, 3, 31)
  li a2, 0x00000000fffffffb
  amominu.w a3, a2, (a0)
  CHECK(a3, 3, 32)
  amomin.w a3, a2, (a0)
  lw a3, 0(a0)
  CHECK(a3, -5, 33)
  lw a3, 4(a0)
  CHECK(a3, 0x77, 34)
  // Doublewords
  la a4, doubleword
  li a1, 0x100000000
  sd a1, 0(a4)
  li a2, -1
  amoadd.d a3, a2, (a4)
  CHECK_REG(a3, a1, 35)
  ld a3, 0(a4)
  li a5, 0xffffffff
  CHECK_REG(a3, a5, 36)
  amominu.d a3, a2, (a4)
  amomin.d a3, a2, (a4)
  CHECK_REG(a3, a5, 37)
  ld a3, 0(a4)
  CHECK(a3, -1, 38)
  amomax.d x0, a1, (a4)
  amomaxu.d a3, a5, (a4)
  CHECK_REG(a3, a1, 39)
  ld a3, 0(a4)
  CHECK_REG(a3, a1, 40)
  CASE_END(30)
#endif

  PASS

  .data
  .balign 8
value:
  .word 0, 0x77
doubleword:
  .dword 0
