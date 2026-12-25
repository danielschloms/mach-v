// LR and SC in compiled code, which are translated to an access of the memory
// and of the reservation: success and failure, rd equal to rs1, rs2 or x0, sign
// extension. amo_fault_compiled.S has the access faults.

#include "test.h"

#define UNMAPPED 0x50000000

  .option arch, +a

START
  la a0, value
  CASE_BEGIN(1)
  li a1, 5
  sw a1, 0(a0)
  // Success, the word behind it does not change
  lr.w a2, (a0)
  CHECK(a2, 5, 1)
  li a1, -6
  sc.w a3, a1, (a0)
  CHECK(a3, 0, 2)
  lw a3, 0(a0)
  CHECK(a3, -6, 3)
  lw a3, 4(a0)
  CHECK(a3, 0x77, 4)
  // The first sc ended the reservation
  li a1, 7
  sc.w a3, a1, (a0)
  CHECK(a3, 1, 5)
  lw a3, 0(a0)
  CHECK(a3, -6, 6)
  // Another address, which ends the reservation as well
  addi a4, a0, 4
  lr.w a2, (a0)
  CHECK(a2, -6, 7)
  sc.w a3, a1, (a4)
  CHECK(a3, 1, 8)
  sc.w a3, a1, (a0)
  CHECK(a3, 1, 9)
  lw a3, 4(a0)
  CHECK(a3, 0x77, 10)
  // The last lr counts
  lr.w a2, (a0)
  lr.w a2, (a4)
  CHECK(a2, 0x77, 11)
  sc.w a3, a1, (a0)
  CHECK(a3, 1, 12)
  // An address that can not be written: no trap without a reservation
  lr.w a2, (a0)
  li a4, UNMAPPED
  sc.w a3, a1, (a4)
  CHECK(a3, 1, 13)
  CASE_END(1)

  // rd = rs1, rd = rs2, all the same, x0
  li a1, 7
  CASE_BEGIN(20)
  mv a4, a0
  lr.w a4, (a4)
  mv a4, a0
  sc.w a4, a1, (a4)
  CHECK(a4, 0, 20)
  lr.w a2, (a0)
  CHECK(a2, 7, 21)
  li a1, 9
  sc.w a1, a1, (a0)
  CHECK(a1, 0, 22)
  lr.w x0, (a0)
  mv a4, a0
  sc.w a4, a4, (a4)
  CHECK(a4, 0, 23)
  lr.w a2, (a0)
  CHECK_REG(a2, a0, 24)
  li a1, 7
  sc.w x0, a1, (a0)
  lw a2, 0(a0)
  CHECK(a2, 7, 25)
  sc.w a2, x0, (a0)
  CHECK(a2, 1, 26)
  CASE_END(20)

  // Compare and swap in a loop with branches: add 1 to value 10 times
  li a4, 10
  sw x0, 0(a0)
1:
  lr.w a1, (a0)
  addi a1, a1, 1
  sc.w a2, a1, (a0)
  bne a2, x0, 1b
  addi a4, a4, -1
  bne a4, x0, 1b
  lw a1, 0(a0)
  CHECK(a1, 10, 30)

#if __riscv_xlen == 64
  la a4, doubleword
  CASE_BEGIN(40)
  li a1, 0x1234567887654321
  sd a1, 0(a4)
  lr.d a2, (a4)
  CHECK_REG(a2, a1, 40)
  not a1, a1
  sc.d a3, a1, (a4)
  CHECK(a3, 0, 41)
  ld a3, 0(a4)
  CHECK_REG(a3, a1, 42)
  // Only the low half is stored
  lr.w a2, (a4)
  sc.w a3, x0, (a4)
  CHECK(a3, 0, 43)
  ld a3, 0(a4)
  srli a1, a1, 32
  slli a1, a1, 32
  CHECK_REG(a3, a1, 44)
  CASE_END(40)
#endif

  PASS

  .data
  .balign 8
value:
  .word 0, 0x77
doubleword:
  .dword 0
