// c.jr with rs1 = x0 (0x8002) is reserved. The decoder accepted it, and the
// program jumped to address 0, its own start. Registered with WILL_FAIL. (Same
// table in gen-decoder.py: c.lwsp/c.ldsp/c.addiw with rd = x0, c.lui and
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
