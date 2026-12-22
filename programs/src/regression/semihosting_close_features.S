// :semihosting-features can be opened and closed, and closing it twice is an
// error. Open bug (TASKS T2.4): SYS_CLOSE calls fclose() on the file, which
// has no host stream (the simulator crashes).

#include "semihosting.h"

START
  li a0, SYS_OPEN
  la a1, open_features
  SEMIHOSTING_CALL
  la t0, fd
  SREG a0, 0(t0)
  bgez a0, 1f
  FAIL(1)
1:
  li a0, SYS_CLOSE
  la a1, fd
  SEMIHOSTING_CALL
  CHECK(a0, 0, 2)

  li a0, SYS_CLOSE
  la a1, fd
  SEMIHOSTING_CALL
  CHECK(a0, -1, 3)

  PASS

  .data
  .balign REGBYTES
// Name, mode (r), length
open_features:
  FIELD features_name, 0, 21
fd:
  FIELD 0
features_name:
  .asciz ":semihosting-features"
