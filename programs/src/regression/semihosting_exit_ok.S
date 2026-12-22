// SYS_EXIT_EXTENDED with ADP_Stopped_ApplicationExit and subcode 0 is a normal
// end and must end the run with code 0. An error in the check of the reason
// (the address of the parameter block instead of the reason) made every such
// exit return 1. Registered with EXIT_STATUS.

#include "semihosting.h"

#define ADP_STOPPED_APPLICATION_EXIT 0x20026

START
  li a0, SYS_EXIT_EXTENDED
  la a1, reason
  SEMIHOSTING_CALL
  // The call must not return
  FAIL(1)

  .data
  .balign REGBYTES
// Reason, subcode
reason:
  FIELD ADP_STOPPED_APPLICATION_EXIT, 0
