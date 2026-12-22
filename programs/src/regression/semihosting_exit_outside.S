// SYS_EXIT_EXTENDED with a parameter block outside of guest memory: the reason
// is unknown, so the run must end with an error. The simulator read it from
// host memory. Registered with WILL_FAIL.

#include "semihosting.h"

#define OUTSIDE 0x7ff00000

START
  li a0, SYS_EXIT_EXTENDED
  li a1, OUTSIDE
  SEMIHOSTING_CALL
  // If the call returned, exit with 0, which WILL_FAIL does not accept
  PASS
