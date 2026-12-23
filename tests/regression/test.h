/**
 * @file
 * @author Daniel Schloms
 * @brief Macros for the regression tests (assembly, no runtime).
 *
 * A test is a sequence of numbered cases. Each case runs three times
 * (CASE_BEGIN/CASE_END), so that with `-s -t 1` its blocks run compiled in
 * the later iterations. A failed check ends the run with the case number as
 * exit code (tohost), PASS with 0. Registers t3-t6 and s10-s11 belong to the
 * macros and the case loop: tests do not keep values in them across macros.
 * Labels 8 and 9 are used by the macros.
 */

#pragma once

// The tohost device: 32 bit address, sign extended on RV64
#if __riscv_xlen == 64
#define TOHOST 0xffffffff80000000
#define LREG ld
#define SREG sd
#define REGBYTES 8
#define XLEN 64
#else
#define TOHOST 0x80000000
#define LREG lw
#define SREG sw
#define REGBYTES 4
#define XLEN 32
#endif

// Exit with code n (0: pass)
#define EXIT(n)                                                                \
  li t6, ((n) << 1) | 1;                                                       \
  li t5, TOHOST;                                                               \
  sw t6, 0(t5);                                                                \
  8 : j 8b

#define PASS EXIT(0)
#define FAIL(n) EXIT(n)

// Fail with code n unless reg == value
#define CHECK(reg, value, n)                                                   \
  li t4, value;                                                                \
  beq reg, t4, 9f;                                                             \
  FAIL(n);                                                                     \
  9:

// Fail with code n unless reg == expected (a register)
#define CHECK_REG(reg, expected, n)                                            \
  beq reg, expected, 9f;                                                       \
  FAIL(n);                                                                     \
  9:

// Entry point. Traps (there should be none) fail with code 100. FS and VS are
// set for tests with F, D and V instructions.
#define START                                                                  \
  .text;                                                                       \
  .globl _start;                                                               \
  _start:                                                                      \
  la t0, .Ltrap;                                                               \
  csrw mtvec, t0;                                                              \
  li t0, 0x2200;                                                               \
  csrs mstatus, t0;                                                            \
  j .Lcases;                                                                   \
  .Ltrap:                                                                      \
  FAIL(100);                                                                   \
  .Lcases:

// A case, run three times: the first iteration is interpreted and records
// the blocks, the later ones run them compiled (with -s -t 1)
#define CASE_BEGIN(n)                                                          \
  li s11, 3;                                                                   \
  .Lcase_##n:

#define CASE_END(n)                                                            \
  addi s11, s11, -1;                                                           \
  bnez s11, .Lcase_##n
