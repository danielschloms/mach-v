// A jump to an address without code is an instruction access fault, with the
// address in mepc and mtval. It ended the simulation, at first even with exit
// code 0, so a crashing program counted as passed.

#include "test.h"

#define CAUSE_INSTRUCTION_ACCESS_FAULT 1
#define RAM_START 0x100000

// Jump to an address and expect a trap
#define JUMP(address)                                                          \
  li s0, address;                                                              \
  la s1, 1f;                                                                   \
  jr s0;                                                                       \
  1:

START
  la t0, .Lhandler
  csrw mtvec, t0

  // s0: the address, s1: where to continue, s2: number of traps
  CASE_BEGIN(1)
  li s2, 0
  // Unmapped
  JUMP(0x50000000)
  // Memory that is not executable
  JUMP(RAM_START)
  // A device
  JUMP(TOHOST)
  CHECK(s2, 3, 2)
#if __riscv_xlen == 64
  // The lower 32 bits are the address of _start
  JUMP(0x100000000)
  CHECK(s2, 4, 3)
#endif
  CASE_END(1)

  PASS

  .balign 4
.Lhandler:
  csrr a0, mcause
  CHECK(a0, CAUSE_INSTRUCTION_ACCESS_FAULT, 4)
  csrr a0, mepc
  CHECK_REG(a0, s0, 5)
  csrr a0, mtval
  CHECK_REG(a0, s0, 6)
  addi s2, s2, 1
  csrw mepc, s1
  mret
