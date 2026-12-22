// SYS_EXIT with a reason other than ADP_Stopped_ApplicationExit is an error
// and must end the run with a nonzero code, whatever the subcode is. Open bug
// (TASKS T2.1): the simulator exits with 0, so a crashed guest passes.
// Registered with WILL_FAIL.

#include "semihosting.h"

#define ADP_STOPPED_RUNTIME_ERROR 0x20023

START
  li a0, SYS_EXIT
#if XLEN == 64
  la a1, reason
#else
  li a1, ADP_STOPPED_RUNTIME_ERROR
#endif
  SEMIHOSTING_CALL
  // If the call returned, exit with 0, which WILL_FAIL does not accept
  PASS

  .data
  .balign REGBYTES
// Reason, subcode
reason:
  FIELD ADP_STOPPED_RUNTIME_ERROR, 0
