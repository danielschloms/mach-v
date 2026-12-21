// An illegal instruction must end the run with an error (until traps exist,
// T5.1). Open bug (TASKS T2.1): handler_illegal does nothing, so the PC never
// advances and the simulator hangs. Registered with WILL_FAIL and a timeout.

#include "test.h"

START
  .4byte 0xffffffff
  // If the instruction were skipped, exit with an error code too
  FAIL(1)
