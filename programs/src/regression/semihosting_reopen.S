// A regular file that gets the descriptor of a closed :tt is no terminal. Open
// bug (TASKS T2.4): SYS_CLOSE only clears is_open, so the new file inherits
// the other flags of the old one (is_tty, and dont_close_host_stream, which
// leaks its host stream).

#include "semihosting.h"

START
  li a0, SYS_OPEN
  la a1, open_tty
  SEMIHOSTING_CALL
  mv s0, a0
  la t0, fd
  SREG a0, 0(t0)
  li a0, SYS_ISTTY
  la a1, fd
  SEMIHOSTING_CALL
  CHECK(a0, 1, 1)
  li a0, SYS_CLOSE
  la a1, fd
  SEMIHOSTING_CALL
  CHECK(a0, 0, 2)

  // The lowest free descriptor: the same one
  li a0, SYS_OPEN
  la a1, open_file
  SEMIHOSTING_CALL
  CHECK_REG(a0, s0, 3)
  li a0, SYS_ISTTY
  la a1, fd
  SEMIHOSTING_CALL
  CHECK(a0, 0, 4)

  PASS

  .data
  .balign REGBYTES
// Name, mode, length
open_tty:
  FIELD tty_name, 4, 3
open_file:
  FIELD file_name, 0, 9
fd:
  FIELD 0
tty_name:
  .asciz ":tt"
file_name:
  .asciz "/dev/null"
