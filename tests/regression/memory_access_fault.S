// Integer, FP and atomic loads and stores at an address without memory, or that
// a device rejects, are access faults: mtval is the first byte that is not
// accessible, a load does not write rd, a store writes nothing. They were
// ignored. First, instructions that fault each time, so they are always
// interpreted, then (from case 30) ones that are compiled with a valid address
// and fault later. An access that faults does not count (INSTRUCTIONS).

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

// Execute a load or store of a0 3 times (s11 from 3 to 1), only the last time
// with the bad address: compiled for a valid one, and expect a trap. Not with a
// branch, as each iteration has to run the same blocks.
#define FAULT_COMPILED(n, cause, bad, tval, ...)                               \
  la s0, 1f;                                                                   \
  li s1, cause;                                                                \
  li s2, tval;                                                                 \
  la s3, 2f;                                                                   \
  li s4, 0;                                                                    \
  la s5, addresses;                                                            \
  li s6, bad;                                                                  \
  SREG s6, 8(s5);                                                              \
  la a2, value;                                                                \
  CASE_BEGIN(n);                                                               \
  slli a0, s11, 3;                                                             \
  add a0, a0, s5;                                                              \
  LREG a0, 0(a0);                                                              \
  li a1, 0x123;                                                                \
  fld fa0, 0(a2);                                                              \
  1 : __VA_ARGS__;                                                             \
  2 : CASE_END(n);                                                             \
  CHECK(s4, 1, n);                                                             \
  /* a1 and fa0 are unchanged */                                               \
  CHECK(a1, 0x123, n);                                                         \
  fsd fa0, 16(a2);                                                             \
  lw a3, 16(a2);                                                               \
  CHECK(a3, 0x01234567, n);                                                    \
  lw a3, 20(a2);                                                               \
  CHECK(a3, 0x3ff00000, n)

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

  FAULT_COMPILED(30, LOAD_FAULT, UNMAPPED, UNMAPPED, lb a1, 0(a0))
  FAULT_COMPILED(31, LOAD_FAULT, UNMAPPED, UNMAPPED, lbu a1, 0(a0))
  FAULT_COMPILED(32, LOAD_FAULT, UNMAPPED, UNMAPPED, lh a1, 0(a0))
  FAULT_COMPILED(33, LOAD_FAULT, UNMAPPED, UNMAPPED, lhu a1, 0(a0))
  FAULT_COMPILED(34, LOAD_FAULT, UNMAPPED, UNMAPPED + 4, c.lw a1, 4(a0))
  FAULT_COMPILED(35, LOAD_FAULT, UNMAPPED, UNMAPPED, lw x0, 0(a0))
  FAULT_COMPILED(36, STORE_FAULT, UNMAPPED, UNMAPPED, sb a1, 0(a0))
  FAULT_COMPILED(37, STORE_FAULT, UNMAPPED, UNMAPPED, sh a1, 0(a0))
  FAULT_COMPILED(38, STORE_FAULT, UNMAPPED, UNMAPPED + 4, c.sw a1, 4(a0))
  FAULT_COMPILED(39, LOAD_FAULT, UNMAPPED, UNMAPPED, flw fa0, 0(a0))
  FAULT_COMPILED(40, LOAD_FAULT, UNMAPPED, UNMAPPED, c.fld fa0, 0(a0))
  FAULT_COMPILED(41, STORE_FAULT, UNMAPPED, UNMAPPED, fsw fa0, 0(a0))
  FAULT_COMPILED(42, STORE_FAULT, UNMAPPED, UNMAPPED, c.fsd fa0, 0(a0))
#if __riscv_xlen == 64
  FAULT_COMPILED(43, LOAD_FAULT, UNMAPPED, UNMAPPED, lwu a1, 0(a0))
  FAULT_COMPILED(44, LOAD_FAULT, UNMAPPED, UNMAPPED, c.ld a1, 0(a0))
  FAULT_COMPILED(45, STORE_FAULT, UNMAPPED, UNMAPPED, c.sd a1, 0(a0))
  // The lower 32 bits are an address in RAM
  FAULT_COMPILED(46, LOAD_FAULT, 0x100000000 + RAM_START,
                 0x100000000 + RAM_START, lw a1, 0(a0))
#else
  FAULT_COMPILED(43, LOAD_FAULT, UNMAPPED, UNMAPPED + 4, c.flw fa0, 4(a0))
  FAULT_COMPILED(44, STORE_FAULT, UNMAPPED, UNMAPPED + 4, c.fsw fa0, 4(a0))
#endif

  // Only the upper or the lower half is accessible. A store writes neither.
  li s7, RAM_END
  sw x0, -4(s7)
  FAULT_COMPILED(47, LOAD_FAULT, RAM_END - 2, RAM_END, lw a1, 0(a0))
  FAULT_COMPILED(48, STORE_FAULT, RAM_END - 2, RAM_END, sw a1, 0(a0))
  FAULT_COMPILED(49, LOAD_FAULT, RAM_END - 4, RAM_END, fld fa0, 0(a0))
  FAULT_COMPILED(50, STORE_FAULT, RAM_END - 4, RAM_END, fsd fa0, 0(a0))
  FAULT_COMPILED(51, STORE_FAULT, RAM_START - 2, RAM_START - 2, sw a1, 0(a0))
  lw a3, -4(s7)
  CHECK(a3, 0, 52)

  // ROM cannot be written, a device rejects the access
  lw s7, 0(x0)
  FAULT_COMPILED(53, STORE_FAULT, 0, 0, sw a1, 0(a0))
  lw a3, 0(x0)
  CHECK_REG(a3, s7, 54)
  FAULT_COMPILED(55, LOAD_FAULT, TOHOST, TOHOST, lw a1, 0(a0))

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
  .dword 0, 0
// By s11
addresses:
  .dword 0, 0, valid, valid
valid:
  .dword 0, 0
