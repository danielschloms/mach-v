// Misaligned AMOs, LR and SC are access faults, although misaligned loads and
// stores are allowed: mtval is the address, neither rd nor memory is written.
// They were executed like aligned ones.

#include "test.h"

#define LOAD_FAULT 5
#define STORE_FAULT 7

  .option arch, +a

// Execute an instruction at value + offset and expect a trap
#define FAULT(cause, offset, ...)                                              \
  la s0, 1f;                                                                   \
  li s1, cause;                                                                \
  la s2, value + offset;                                                       \
  la s3, 2f;                                                                   \
  mv a0, s2;                                                                   \
  1 : __VA_ARGS__;                                                             \
  2:

START
  la t0, .Lhandler
  csrw mtvec, t0

  // s0: the address of the instruction, s1: mcause, s2: mtval, s3: where to
  // continue, s4: number of traps
  CASE_BEGIN(1)
  li s4, 0
  li a1, 0x123
  li a2, 0x456
  FAULT(STORE_FAULT, 1, amoadd.w a1, a2, (a0))
  FAULT(STORE_FAULT, 2, amoswap.w a1, a2, (a0))
  FAULT(STORE_FAULT, 3, amomaxu.w a1, a2, (a0))
  FAULT(LOAD_FAULT, 2, lr.w a1, (a0))
  // Also without a reservation
  FAULT(STORE_FAULT, 2, sc.w a1, a2, (a0))
#if __riscv_xlen == 64
  // Aligned for a word, but not for a doubleword
  FAULT(STORE_FAULT, 4, amoadd.d a1, a2, (a0))
  FAULT(LOAD_FAULT, 4, lr.d a1, (a0))
  FAULT(STORE_FAULT, 4, sc.d a1, a2, (a0))
  addi s4, s4, -3
#endif
  CHECK(s4, 5, 2)
  CHECK(a1, 0x123, 3)
  la a0, value
  lw a1, 0(a0)
  CHECK(a1, 0x11223344, 4)
  lw a1, 4(a0)
  CHECK(a1, 0x55667788, 5)

  // Aligned to 4 bytes: allowed for a word
  addi a0, a0, 4
  lr.w a1, (a0)
  CHECK(a1, 0x55667788, 6)
  sc.w a2, a1, (a0)
  CHECK(a2, 0, 7)
  amoor.w a1, x0, (a0)
  CHECK(a1, 0x55667788, 8)
  CASE_END(1)

  PASS

  .balign 4
.Lhandler:
  csrr a3, mcause
  CHECK_REG(a3, s1, 9)
  csrr a3, mepc
  CHECK_REG(a3, s0, 10)
  csrr a3, mtval
  CHECK_REG(a3, s2, 11)
  addi s4, s4, 1
  csrw mepc, s3
  mret

  .data
  .balign 8
value:
  .word 0x11223344, 0x55667788
