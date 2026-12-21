// A jump to unmapped memory must not end the run successfully. Open bug
// (TASKS T2.1): both simulators stop silently with exit code 0, so a crashing
// program counts as passed. Registered with WILL_FAIL: it passes once the
// simulator exits with a nonzero code (later: a trap, T5.1).

#include "test.h"

START
  li t0, 0x50000000
  jr t0
  // Not reached; if the jump were ignored, exit with an error code too
  FAIL(1)
