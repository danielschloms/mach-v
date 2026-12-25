// A load into x0 still reads, as reading a device can have side effects. Was:
// compiled code left out the load. The tohost device prints a warning for each
// read; CMakeLists.txt gives the number of reads. It rejects them, so they are
// access faults (compiled code still ignores these, TASKS T5.1). The first
// 2 iterations read memory, so that the loads are compiled for the third.

#include "test.h"

START
  la t0, .Lhandler
  csrw mtvec, t0

  CASE_BEGIN(1)
  // Not with a branch, as each iteration has to run the same blocks
  la a0, addresses
  slli a1, s11, 3
  add a0, a0, a1
  LREG a0, 0(a0)
  .option push
  .option norvc
  lb x0, 0(a0)
  lbu x0, 0(a0)
  lh x0, 0(a0)
  lhu x0, 0(a0)
  lw x0, 0(a0)
#if __riscv_xlen == 64
  lwu x0, 0(a0)
  ld x0, 0(a0)
#endif
  .option pop
  mv a1, x0
  CHECK(a1, 0, 1)
  CASE_END(1)
  PASS

  .balign 4
.Lhandler:
  // Continue behind the load
  csrr a2, mepc
  addi a2, a2, 4
  csrw mepc, a2
  mret

  .data
  .balign 8
value:
  .dword -1
// By s11, which counts from 3 to 1
addresses:
  .dword 0, TOHOST, value, value
