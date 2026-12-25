// Atomic instructions that are compiled with a valid address, and have an
// access fault later (unmapped, misaligned, or ROM): compiled code skipped them
// without a trap. memory_access_fault.S and amo_misaligned.S have the faults of
// interpreted ones.

#include "test.h"

#define UNMAPPED 0x50000000
#define LOAD_FAULT 5
#define STORE_FAULT 7

  .option arch, +a

// The instruction runs 3 times (s11 from 3 to 1): with the address value,
// value, and then the faulting one. Not with a branch, as each iteration has to
// run the same blocks. rd is a1 (0x123 before), and a3 counts the instructions
// around it, so that both have to be written back and kept. The last one of
// the instructions (4 bytes) faults.
#define FAULT(n, cause, address, ...)                                          \
  la s0, 1f - 4;                                                               \
  li s1, cause;                                                                \
  la s2, address;                                                              \
  la s3, addresses;                                                            \
  SREG s2, 8(s3);                                                              \
  li s4, 0;                                                                    \
  CASE_BEGIN(n);                                                               \
  la a0, addresses;                                                            \
  slli a1, s11, 3;                                                             \
  add a0, a0, a1;                                                              \
  LREG a0, 0(a0);                                                              \
  li a1, 0x123;                                                                \
  li a2, 0x456;                                                                \
  li a3, 0x77;                                                                 \
  addi a3, a3, 1;                                                              \
  __VA_ARGS__;                                                                 \
  1 : addi a3, a3, 1;                                                          \
  CHECK(a3, 0x79, n + 1);                                                      \
  CASE_END(n);                                                                 \
  CHECK(s4, 1, n + 2);                                                         \
  CHECK(a1, 0x123, n + 3)

START
  la t0, .Lhandler
  csrw mtvec, t0

  // s0: the address of the instruction, s1: mcause, s2: mtval, s4: number of
  // traps
  FAULT(1, STORE_FAULT, UNMAPPED, amoadd.w a1, a2, (a0))
  FAULT(5, STORE_FAULT, value + 2, amoswap.w a1, a2, (a0))
  FAULT(9, STORE_FAULT, rom, amomax.w a1, a2, (a0))
  FAULT(13, LOAD_FAULT, UNMAPPED, lr.w a1, (a0))
  FAULT(17, LOAD_FAULT, value + 2, lr.w a1, (a0))
  FAULT(21, STORE_FAULT, value + 2, sc.w a1, a2, (a0))
  // With a reservation. The trap must not depend on how often sc is tried.
  FAULT(25, STORE_FAULT, rom, lr.w a4, (a0); sc.w a1, a2, (a0))
#if __riscv_xlen == 64
  FAULT(29, STORE_FAULT, UNMAPPED, amoadd.d a1, a2, (a0))
  // Aligned for a word, but not for a doubleword
  FAULT(33, STORE_FAULT, value + 4, amoadd.d a1, a2, (a0))
  FAULT(37, LOAD_FAULT, value + 4, lr.d a1, (a0))
  FAULT(41, STORE_FAULT, rom, lr.d a4, (a0); sc.d a1, a2, (a0))
#endif

  PASS

  .balign 4
.Lhandler:
  csrr a4, mepc
  CHECK_REG(a4, s0, 50)
  csrr a5, mcause
  CHECK_REG(a5, s1, 51)
  csrr a5, mtval
  CHECK_REG(a5, s2, 52)
  // Only the last iteration, with the registers from before the instruction
  CHECK(s11, 1, 53)
  CHECK(a1, 0x123, 54)
  CHECK(a3, 0x78, 55)
  addi s4, s4, 1
  addi a4, a4, 4
  csrw mepc, a4
  mret

  // Can be read, but not written
  .balign 8
rom:
  .dword 0

  .data
  .balign 8
value:
  .dword 0
// By s11
addresses:
  .dword 0, 0, value, value
