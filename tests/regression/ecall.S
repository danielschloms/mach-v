// ecall traps as a whole: MPIE <- MIE, MIE <- 0, MPP <- M and mtval <- 0. It
// only wrote mepc and mcause, so interrupts stayed enabled in the handler, and
// mret did not restore MIE.

#include "test.h"

#define CAUSE_ECALL_M 11
#define MIE 0x8
#define MPIE 0x80
#define MPP 0x1800
#define FS 0x6000

START

  CASE_BEGIN(1)
  // MIE = 1, MPIE = 0, MPP = 0 (no interrupt source is enabled)
  la t0, .Lhandler
  csrw mtvec, t0
  li t0, MPIE | MPP
  csrc mstatus, t0
  li t0, MIE
  csrs mstatus, t0
  li t0, 0x123
  csrw mtval, t0
  csrw mcause, zero
  // The handler sees and changes the registers of the block with the ecall
  addi a5, s11, 5
  li a6, 0
.Lecall:
  ecall
  // Back from the handler
  addi a1, s11, 7
  CHECK_REG(a6, a1, 2)
  csrr a0, mstatus
  andi a1, a0, MIE
  CHECK(a1, MIE, 3)
  CASE_END(1)

  CASE_BEGIN(10)
  // MIE = 0, MPIE = 1
  la t0, .Lhandler_disabled
  csrw mtvec, t0
  li t0, MIE
  csrc mstatus, t0
  li t0, MPIE
  csrs mstatus, t0
  ecall
  FAIL(10)
  .balign 4
.Lhandler_disabled:
  csrr a0, mstatus
  andi a1, a0, MIE | MPIE
  CHECK(a1, 0, 11)
  CASE_END(10)

  PASS

  .balign 4
.Lhandler:
  csrr a0, mstatus
  andi a1, a0, MIE
  CHECK(a1, 0, 4)
  andi a1, a0, MPIE
  CHECK(a1, MPIE, 5)
  li t0, MPP
  and a1, a0, t0
  CHECK(a1, MPP, 6)
  // The other bits do not change (FS was set by START)
  li t0, FS
  and a1, a0, t0
  CHECK(a1, 0x2000, 7)
  csrr a0, mcause
  CHECK(a0, CAUSE_ECALL_M, 8)
  csrr a0, mtval
  CHECK(a0, 0, 9)
  csrr a0, mepc
  la a1, .Lecall
  CHECK_REG(a0, a1, 12)
  // Return behind the ecall
  addi a0, a0, 4
  csrw mepc, a0
  addi a6, a5, 2
  mret
