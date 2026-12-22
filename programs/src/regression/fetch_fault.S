// A jump to unmapped memory must not end the run successfully. Both
// simulators stopped silently with exit code 0, so a crashing program counted
// as passed. Registered with WILL_FAIL: the simulator must exit with a nonzero
// code (later: a trap, TASKS T5.1).

#include "test.h"

START
  li t0, 0x50000000
  jr t0
  // Not reached; if the jump were ignored, exit with an error code too
  FAIL(1)
