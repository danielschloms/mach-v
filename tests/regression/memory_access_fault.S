// Integer, FP and atomic loads and stores at an address without memory, or that
// a device rejects, are access faults: mtval is the first byte that is not
// accessible, a load does not write rd, a store writes nothing. They were
// ignored. A load or store that faults is always interpreted here. Not covered
// yet (TASKS T5.1): one that is compiled first, and faults later.

#include "test.h"

#define LOAD_FAULT 5
#define STORE_FAULT 7
#define UNMAPPED 0x50000000
#define RAM_START 0x100000
#define RAM_END 0x200000

  .option arch, +a

// Execute a load or store and expect a trap
#define FAULT(cause, address, ...)                                             \
  la s0, 1f;                                                                   \
  li s1, cause;                                                                \
  li s2, address;                                                              \
  la s3, 2f;                                                                   \
  1 : __VA_ARGS__;                                                             \
  2:

START
  la t0, .Lhandler
  csrw mtvec, t0

  // s0: the address of the instruction, s1: mcause, s2: mtval, s3: where to
  // continue, s4: number of traps
  CASE_BEGIN(1)
  li s4, 0
  li a0, UNMAPPED
  li a1, 0x123
  FAULT(LOAD_FAULT, UNMAPPED, lb a1, 0(a0))
  FAULT(LOAD_FAULT, UNMAPPED + 1, lbu a1, 1(a0))
  FAULT(LOAD_FAULT, UNMAPPED + 2, lh a1, 2(a0))
  FAULT(LOAD_FAULT, UNMAPPED, lhu a1, 0(a0))
  FAULT(LOAD_FAULT, UNMAPPED - 4, lw a1, -4(a0))
  FAULT(LOAD_FAULT, UNMAPPED, lw x0, 0(a0))
  FAULT(LOAD_FAULT, UNMAPPED + 4, c.lw a1, 4(a0))
  CHECK(a1, 0x123, 2)
  FAULT(STORE_FAULT, UNMAPPED, sb a1, 0(a0))
  FAULT(STORE_FAULT, UNMAPPED, sh a1, 0(a0))
  FAULT(STORE_FAULT, UNMAPPED, sw a1, 0(a0))
  FAULT(STORE_FAULT, UNMAPPED + 4, c.sw a1, 4(a0))
  CHECK(s4, 11, 3)
  CASE_END(1)

  // ROM cannot be written, a device rejects the access
  CASE_BEGIN(4)
  li s4, 0
  lw a1, 0(x0)
  FAULT(STORE_FAULT, 0, sw x0, 0(x0))
  lw a2, 0(x0)
  CHECK_REG(a1, a2, 5)
  li a0, TOHOST
  FAULT(LOAD_FAULT, TOHOST, lw a1, 0(a0))
  CHECK_REG(a1, a2, 6)
  CHECK(s4, 2, 7)
  CASE_END(4)

  // Only the upper or the lower half is accessible
  CASE_BEGIN(8)
  li s4, 0
  li a0, RAM_END
  li a1, 0x123
  sh a1, -2(a0)
  FAULT(LOAD_FAULT, RAM_END, lw a1, -2(a0))
  FAULT(STORE_FAULT, RAM_END, sw x0, -2(a0))
  lh a2, -2(a0)
  CHECK(a2, 0x123, 9)
  li a0, RAM_START
  FAULT(STORE_FAULT, RAM_START - 2, sw x0, -2(a0))
  CHECK(s4, 3, 10)
  CASE_END(8)

#if __riscv_xlen == 64
  // The lower 32 bits are an address in RAM
  CASE_BEGIN(11)
  li s4, 0
  li a0, 0x100000000 + RAM_START
  li a1, 0x123
  FAULT(LOAD_FAULT, 0x100000000 + RAM_START, ld a1, 0(a0))
  FAULT(LOAD_FAULT, 0x100000000 + RAM_START, lwu a1, 0(a0))
  FAULT(LOAD_FAULT, 0x100000000 + RAM_START, c.ld a1, 0(a0))
  CHECK(a1, 0x123, 12)
  FAULT(STORE_FAULT, 0x100000000 + RAM_START, sd a1, 0(a0))
  FAULT(STORE_FAULT, 0x100000000 + RAM_START, c.sd a1, 0(a0))
  CHECK(s4, 5, 13)
  CASE_END(11)
#endif

  // FP loads and stores
  CASE_BEGIN(17)
  li s4, 0
  li a0, UNMAPPED
  la a2, value
  fld fa0, 0(a2)
  FAULT(LOAD_FAULT, UNMAPPED - 4, flw fa0, -4(a0))
  FAULT(LOAD_FAULT, UNMAPPED, fld fa0, 0(a0))
  FAULT(LOAD_FAULT, UNMAPPED + 8, c.fld fa0, 8(a0))
  FAULT(STORE_FAULT, UNMAPPED, fsw fa0, 0(a0))
  FAULT(STORE_FAULT, UNMAPPED, fsd fa0, 0(a0))
  FAULT(STORE_FAULT, UNMAPPED + 8, c.fsd fa0, 8(a0))
#if __riscv_xlen == 32
  FAULT(LOAD_FAULT, UNMAPPED + 4, c.flw fa0, 4(a0))
  FAULT(STORE_FAULT, UNMAPPED + 4, c.fsw fa0, 4(a0))
  addi s4, s4, -2
#endif
  CHECK(s4, 6, 18)
  // Only the lower half is accessible
  li a0, RAM_END
  sw x0, -4(a0)
  FAULT(LOAD_FAULT, RAM_END, fld fa0, -4(a0))
  FAULT(STORE_FAULT, RAM_END, fsd fa0, -4(a0))
  lw a1, -4(a0)
  CHECK(a1, 0, 19)
  // A device rejects the access
  li a0, TOHOST
  FAULT(LOAD_FAULT, TOHOST, flw fa0, 0(a0))
  CHECK(s4, 9, 20)
  // fa0 is unchanged
  la a2, buffer
  fsd fa0, 0(a2)
  lw a1, 0(a2)
  CHECK(a1, 0x01234567, 21)
  lw a1, 4(a2)
  CHECK(a1, 0x3ff00000, 22)
  CASE_END(17)

  // Atomics: only lr has a load access fault
  CASE_BEGIN(23)
  li s4, 0
  li a0, UNMAPPED
  li a1, 0x123
  li a2, 0x456
  FAULT(LOAD_FAULT, UNMAPPED, lr.w a1, (a0))
  FAULT(STORE_FAULT, UNMAPPED, amoadd.w a1, a2, (a0))
  FAULT(STORE_FAULT, UNMAPPED, amoswap.w a1, a2, (a0))
#if __riscv_xlen == 64
  FAULT(LOAD_FAULT, UNMAPPED, lr.d a1, (a0))
  FAULT(STORE_FAULT, UNMAPPED, amoadd.d a1, a2, (a0))
  addi s4, s4, -2
#endif
  // The failed lr reserved nothing, so sc does not access memory
  sc.w a3, a2, (a0)
  CHECK(a3, 1, 24)
  // ROM can be read, but not written
  lw s5, 0(x0)
  FAULT(STORE_FAULT, 0, amoswap.w a1, a2, (x0))
  CHECK(a1, 0x123, 25)
  lr.w a3, (x0)
  CHECK_REG(a3, s5, 26)
  FAULT(STORE_FAULT, 0, sc.w a1, a2, (x0))
  lw a3, 0(x0)
  CHECK_REG(a3, s5, 27)
  // A device rejects the read
  li a0, TOHOST
  FAULT(STORE_FAULT, TOHOST, amoadd.w a1, a2, (a0))
  CHECK(a1, 0x123, 28)
  CHECK(s4, 6, 29)
  CASE_END(23)

  PASS

  .balign 4
.Lhandler:
  csrr a3, mcause
  CHECK_REG(a3, s1, 14)
  csrr a3, mepc
  CHECK_REG(a3, s0, 15)
  csrr a3, mtval
  CHECK_REG(a3, s2, 16)
  addi s4, s4, 1
  csrw mepc, s3
  mret

  .data
  .balign 8
value:
  .word 0x01234567, 0x3ff00000
buffer:
  .dword 0
