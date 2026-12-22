// clz a0, a0 (Zbb, not supported) only differs from slli in the upper bits of
// the immediate. The decoder did not check these fixed bits, nor those of
// about 80 other instructions (e.g. jalr, fsqrt.s), and executed it as slli.
// Registered with WILL_FAIL.

#include "test.h"

START
  .4byte 0x60051513
  // If it was executed, exit with 0, which WILL_FAIL does not accept
  PASS
