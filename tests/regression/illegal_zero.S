// 0x0000 is defined to be illegal, so that jumps into cleared memory are
// caught. The decoder took it for c.addi4spn with an immediate of 0, which is
// reserved. Registered with WILL_FAIL.

#include "test.h"

START
  .2byte 0x0000
  // If it was executed, exit with 0, which WILL_FAIL does not accept
  PASS
