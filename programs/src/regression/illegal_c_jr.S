// c.jr with rs1 = x0 (0x8002) is reserved. Open bug (TASKS T2.1): the decoder
// accepts it, and the program jumps to address 0, its own start. Registered
// with WILL_FAIL. (Also accepted: c.lwsp/c.ldsp with rd = x0, c.lui and
// c.addi16sp with an immediate of 0.)

#include "test.h"

START
  // Registers start as 0: s0 is set only if the program was started again.
  // Then exit with 0, which WILL_FAIL does not accept.
  beqz s0, 1f
  PASS
1:
  li s0, 1
  .2byte 0x8002
  PASS
