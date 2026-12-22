/**
 * @file
 * @author Daniel Schloms
 * @brief Macros for regression tests that use semihosting calls.
 */

#pragma once

#include "test.h"

#define SYS_OPEN 0x01
#define SYS_CLOSE 0x02
#define SYS_WRITEC 0x03
#define SYS_WRITE0 0x04
#define SYS_WRITE 0x05
#define SYS_READ 0x06
#define SYS_ISTTY 0x09
#define SYS_SEEK 0x0a
#define SYS_ERRNO 0x13
#define SYS_EXIT 0x18
#define SYS_EXIT_EXTENDED 0x20

// A field of a parameter block (XLEN bits)
#if XLEN == 64
#define FIELD .dword
#else
#define FIELD .word
#endif

// The semihosting call: a0 = operation, a1 = parameter; result in a0
#define SEMIHOSTING_CALL                                                       \
  .option push;                                                                \
  .option norvc;                                                               \
  .balign 16;                                                                  \
  slli x0, x0, 0x1f;                                                           \
  ebreak;                                                                      \
  srai x0, x0, 7;                                                              \
  .option pop
