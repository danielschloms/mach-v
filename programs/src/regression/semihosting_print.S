// SYS_WRITEC and SYS_WRITE0 take the address of the character or string in a1
// itself, not of a parameter block. Open bug (TASKS T2.4): the handlers read
// a pointer from that address and print from there (the simulator crashes).
// Registered with OUTPUT, the expected text.

#include "semihosting.h"

START
  li a0, SYS_WRITEC
  la a1, character
  SEMIHOSTING_CALL
  li a0, SYS_WRITE0
  la a1, string
  SEMIHOSTING_CALL
  PASS

  .data
// Not a valid address if read as a pointer
character:
  .ascii "[~~~~~~~"
string:
  .asciz "semihosting_print]\n"
