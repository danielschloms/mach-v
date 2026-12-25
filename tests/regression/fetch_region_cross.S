// A 32-bit instruction whose upper half is not executable is an instruction
// access fault: mepc is the address of the instruction, mtval that of the upper
// half. The lower half of "jr ra" is in the last 2 bytes of ROM (see
// CMakeLists.txt), the upper half (0) in the first 2 bytes of RAM. Goes with
// fetch_region_end: the upper half may only be left out for compressed
// instructions.

#include "test.h"

#define CAUSE_INSTRUCTION_ACCESS_FAULT 1
#define RAM_START 0x100000

START
  la t0, .Lhandler
  csrw mtvec, t0
  li t0, RAM_START
  sh zero, 0(t0)

  CASE_BEGIN(1)
  li s0, 0
  call romend_function
  // If it was executed, there was no trap
  CHECK(s0, 1, 2)
  CASE_END(1)

  PASS

  .balign 4
.Lhandler:
  csrr a0, mcause
  CHECK(a0, CAUSE_INSTRUCTION_ACCESS_FAULT, 3)
  csrr a0, mepc
  li a1, RAM_START - 2
  CHECK_REG(a0, a1, 4)
  csrr a0, mtval
  li a1, RAM_START
  CHECK_REG(a0, a1, 5)
  li s0, 1
  csrw mepc, ra
  mret

  .section .romend, "ax"
  .option push
  .option rvc
romend_function:
  // The block with this instruction ends at the fault
  c.nop
  .option pop
  .half 0x8067
