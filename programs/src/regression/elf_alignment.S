// Segments that are aligned to 64 KiB, not to 4 KiB (max-page-size, see
// CMakeLists.txt), also load: the loader copies them. It refused every
// alignment but the page size of the host.

#include "test.h"

START
  la t0, value
  lw a0, 0(t0)
  CHECK(a0, 1234, 1)
  PASS

  .data
  .balign 4
value:
  .word 1234
