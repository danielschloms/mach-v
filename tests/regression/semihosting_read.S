// SYS_READ, SYS_SEEK and SYS_OPEN with buffers that must be checked. The
// handlers wrote anywhere in host memory, also into the ROM, whose decoded
// instructions are cached; every read of :semihosting-features started at its
// first byte; and the length of a file name was ignored.

#include "semihosting.h"

#define OUTSIDE 0x7ff00000
#define EFAULT 14

// a0 = operation(a1 = block)
#define CALL(operation, block)                                                 \
  li a0, operation;                                                            \
  la a1, block;                                                                \
  SEMIHOSTING_CALL

START
  // /dev/zero without a terminator: the name ends after its length
  CALL(SYS_OPEN, open_zero)
  bgez a0, 1f
  FAIL(1)
1:
  la t0, read_ok
  SREG a0, 0(t0)
  la t0, read_outside
  SREG a0, 0(t0)
  la t0, read_wrap
  SREG a0, 0(t0)
  la t0, read_rom
  SREG a0, 0(t0)

  // A valid buffer: all 4 bytes are read
  CALL(SYS_READ, read_ok)
  CHECK(a0, 0, 2)
  la t0, buffer
  lw a2, 0(t0)
  CHECK(a2, 0, 3)

  // Failed reads return the number of bytes that are left
  CALL(SYS_READ, read_outside)
  CHECK(a0, 64, 4)
  li a0, SYS_ERRNO
  SEMIHOSTING_CALL
  CHECK(a0, EFAULT, 5)
  // The end of the buffer is not in memory, address + length overflows
  CALL(SYS_READ, read_wrap)
  CHECK(a0, -16, 6)
  // ROM: not writable, keeps its value
  CALL(SYS_READ, read_rom)
  CHECK(a0, 4, 7)
  la t0, rom_word
  lw a2, 0(t0)
  CHECK(a2, 0x12345678, 8)

  // The features file in two parts: "SHFB" (magic), then the flags
  CALL(SYS_OPEN, open_features)
  bgez a0, 1f
  FAIL(9)
1:
  la t0, read_magic
  SREG a0, 0(t0)
  la t0, read_flags
  SREG a0, 0(t0)
  la t0, seek_features
  SREG a0, 0(t0)
  CALL(SYS_READ, read_magic)
  CHECK(a0, 0, 10)
  CALL(SYS_READ, read_flags)
  // 4 requested, 1 left
  CHECK(a0, 3, 11)
  la t0, buffer
  lbu a2, 0(t0)
  CHECK(a2, 3, 12)
  // And from the third byte of the magic
  CALL(SYS_SEEK, seek_features)
  CHECK(a0, 0, 13)
  CALL(SYS_READ, read_flags)
  CHECK(a0, 1, 14)
  la t0, buffer
  lbu a2, 0(t0)
  CHECK(a2, 0x46, 15)

  PASS

  .balign 4
rom_word:
  .word 0x12345678

  .data
  .balign REGBYTES
// Name, mode (rb), length
open_zero:
  FIELD zero_name, 1, 9
open_features:
  FIELD features_name, 0, 21
// fd, buffer, length
read_ok:
  FIELD 0, buffer, 4
read_outside:
  FIELD 0, OUTSIDE, 64
read_wrap:
  FIELD 0, buffer, -16
read_rom:
  FIELD 0, rom_word, 4
read_magic:
  FIELD 0, buffer, 4
read_flags:
  FIELD 0, buffer, 4
// fd, position
seek_features:
  FIELD 0, 2
buffer:
  .word 0xffffffff
zero_name:
  .ascii "/dev/zero~~~"
features_name:
  .asciz ":semihosting-features"
