/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements a basic exception handler for RISC-V.
 */

#include "macros.h"
#include "xcause.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

__attribute__((weak)) void mti_interrupt_handler() {
  asm volatile("csrc mip, %0" ::"r"(1UL << 7) : "memory");
}

void m_trap_handler(REG mcause, REG mepc) {
  unsigned compressed = ((*(uint16_t *)mepc) & 0b11) != 0b11;
  unsigned increment = 2 + ((!compressed) * 2);
  REG new_mepc = mepc + increment;
  switch (mcause) {
  case M_MACHINE_TIMER_INTERRUPT:
    mti_interrupt_handler();
    break;
  case M_SUPERVISOR_SOFTWARE_INTERRUPT:
  case M_MACHINE_SOFTWARE_INTERRUPT:
  case M_SUPERVISOR_TIMER_INTERRUPT:
  case M_SUPERVISOR_EXTERNAL_INTERRUPT:
  case M_MACHINE_EXTERNAL_INTERRUPT:
  case M_COUNTER_OVERFLOW_INTERRUPT:
  case M_INSTRUCTION_ADDRESS_MISALIGNED:
  case M_INSTRUCTION_ACCESS_FAULT:
  case M_ILLEGAL_INSTRUCTION:
  case M_BREAKPOINT:
  case M_LOAD_ADDRESS_MISALIGNED:
  case M_LOAD_ACCESS_FAULT:
  case M_STORE_AMO_ADDRESS_MISALIGNED:
  case M_STORE_AMO_ACCESS_FAULT:
  case M_ENVIRONMENT_CALL_U:
  case M_ENVIRONMENT_CALL_S:
  case M_ENVIRONMENT_CALL_M:
  case M_INSTRUCTION_PAGE_FAULT:
  case M_LOAD_PAGE_FAULT:
  case M_STORE_AMO_PAGE_FAULT:
  case M_DOUBLE_TRAP:
  case M_SOFTWARE_CHECK:
  case M_HARDWARE_ERROR: {
    // asm volatile("csrw mepc, %0" : : "r"(new_mepc));
    asm volatile("csrw mepc, %[new_mepc]" : : [new_mepc] "r"(new_mepc));
  } break;
  default:
    printf("Unknown mcause code %lu, exiting\n", (unsigned long)mcause);
    exit(1);
  }
}