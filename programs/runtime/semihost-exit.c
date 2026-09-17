/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements _exit for semihosting to include
 * SYS_EXIT_EXTENDED.
 */

#include "stdio.h"

#define ADP_Stopped_ApplicationExit 0x20026
#define SYS_EXIT 0x18
#define SYS_EXIT_EXTENDED 0x20

void sh_exit(int status) {
  // printf("MyVersion\n");
  long fields[] = {ADP_Stopped_ApplicationExit, status};
  register long a1 asm("a1") = (long)fields;
  register long a0 asm("a0") = SYS_EXIT_EXTENDED;
  // #if __riscv_xlen == 32

  // #else
  //   register long a0 asm("a0") = SYS_EXIT;
  // #endif
  // Semihosting call sequence
  asm volatile(".balign 16             \n"
               ".option push           \n"
               ".option norvc          \n"
               "slli zero, zero, 0x1f  \n"
               "ebreak                 \n"
               "srai zero, zero, 0x7   \n"
               ".option pop            \n"
               : "+r"(a0)
               : "r"(a1)
               : "memory");

  while (1) {
  }
}

void __wrap__exit(int status) {
  sh_exit(status);
  while (1) {
  }
}