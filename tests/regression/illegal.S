// An illegal instruction must end the run with an error (until traps exist,
// TASKS T5.1). It was ignored without advancing the PC, so the simulator hung.
// Registered with WILL_FAIL.

#include "test.h"

START
  .4byte 0xffffffff
  // If the instruction were skipped, exit with an error code too
  FAIL(1)
