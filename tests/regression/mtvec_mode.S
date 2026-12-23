// Exceptions jump to the base address of mtvec, also in vectored mode (only
// interrupts are vectored): the mode in the low 2 bits is not part of the
// address. ecall jumped to mtvec as it is, an odd address, where the simulator
// hung or stopped.

#include "test.h"

#define CAUSE_ECALL_M 11
#define VECTORED 1

START
  la t0, .Lhandler
  ori t0, t0, VECTORED
  csrw mtvec, t0

  CASE_BEGIN(1)
  ecall
.Lecall_end:
  FAIL(1)

  .balign 256
.Lhandler:
  csrr a0, mcause
  CHECK(a0, CAUSE_ECALL_M, 2)
  csrr a0, mepc
  la a1, .Lecall_end - 4
  CHECK_REG(a0, a1, 3)
  CASE_END(1)

  PASS
