/**
 * @file
 * @brief Startup and exit code of the random programs (difftest.py).
 *
 * Fills the data memory with a pattern and runs the function snippy generated
 * three times: code outside of its loops is only compiled if it runs again.
 * After every pass, the registers are stored behind the data memory (every
 * pass overwrites them with its own start values). Exits through tohost with a
 * checksum over the data memory and the registers.
 *
 * Defined by difftest.py:
 *   SEED        start value of the data memory pattern
 *   FRM         initial rounding mode (0-4)
 *   TOHOST      address of the tohost device
 *   WARMUP      number of passes before the 3 that are compared (default: 0),
 *               so that the background compiler finishes while the program runs
 *   DUMP        print the data memory and the registers before the exit:
 *               MACHV (through semihosting) or SPIKE (through tohost)
 */

#ifndef WARMUP
#define WARMUP 0
#endif

#define MACHV 1
#define SPIKE 2

#if __riscv_xlen == 64
#define SREG sd
#define LREG ld
#define SRL32 srliw
#else
#define SREG sw
#define LREG lw
#define SRL32 srli
#endif

  .section .text.init, "ax"
  .globl _start
_start:
  li t0, 0x2200 // mstatus: FS and VS on
  csrs mstatus, t0
  fsrmi FRM
  csrw mscratch, zero

  // Data memory: a linear congruential generator
  la a0, __data_start
  la a1, __state_end
  li a2, SEED
  li a3, 1103515245
  li a4, 12345
1:
  mul a2, a2, a3
  add a2, a2, a4
  srli a5, a2, 16
  xor a5, a5, a2
  sw a5, 0(a0)
  addi a0, a0, 4
  bne a0, a1, 1b

#if WARMUP > 0
  // The generated code changes all registers: the counter is in memory
  li t0, WARMUP
  la t1, __next_state
  SREG t0, 0(t1)
.Lwarmup:
  la t0, SnippyFunction
  jalr t0
  la t1, __next_state
  LREG t0, 0(t1)
  addi t0, t0, -1
  SREG t0, 0(t1)
  bnez t0, .Lwarmup
#endif

  la t0, __state
  la t1, __next_state
  SREG t0, 0(t1)
.Lpass:
  la t0, SnippyFunction
  jalr t0

  // The generated code changes all registers. Only ra has a known value (the
  // return address), so it is free to use
  la ra, __next_state
  LREG ra, 0(ra)
  // x0-x31 (without ra), f0-f31, fcsr, mscratch, 8 bytes each. On RV32, the
  // upper halves of the integer registers keep the pattern
  .irp n, 0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
  SREG x\n, (8 * \n)(ra)
  .endr
  .irp n, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
  fsd f\n, (256 + 8 * \n)(ra)
  .endr
  csrr t0, fcsr
  SREG t0, 512(ra)
  csrr t0, mscratch
  SREG t0, 520(ra)

  addi t0, ra, 528
  la t1, __next_state
  SREG t0, 0(t1)
  la t1, __state_end
  bne t0, t1, .Lpass

#ifdef DUMP
  // Prints the data memory and the registers, a word in hex per line
  la s0, __data_start
  la s1, __state_end
  la s3, __next_state // a character for the simulator
.Lword:
  li a0, '\n'
  jal putchar
  lw s2, 0(s0)
  li s4, 28
.Ldigit:
  srl a0, s2, s4
  andi a0, a0, 15
  li t0, 10
  blt a0, t0, .Ldecimal
  addi a0, a0, 'a' - '0' - 10
.Ldecimal:
  addi a0, a0, '0'
  jal putchar
  addi s4, s4, -4
  bgez s4, .Ldigit
  addi s0, s0, 4
  bne s0, s1, .Lword
  li a0, '\n'
  jal putchar
  j .Lchecksum

  // putchar(a0), changes a0, a1 and t0
putchar:
#if DUMP == SPIKE
  // Device 1 (console), command 1 (write), as one 64 bit store
  sw a0, 0(s3)
  li t0, 0x01010000
  sw t0, 4(s3)
  fld ft0, 0(s3)
  li t0, TOHOST
  fsd ft0, 0(t0)
  // Spike clears it when it is done
.Lwait:
  lw a0, 4(t0)
  bnez a0, .Lwait
#else
  // Semihosting: SYS_WRITEC. The three instructions must not be compressed
  sw a0, 0(s3)
  li a0, 3
  mv a1, s3
  .option push
  .option norvc
  .balign 16
  slli x0, x0, 0x1f
  ebreak
  srai x0, x0, 7
  .option pop
#endif
  ret

.Lchecksum:
#endif

  // FNV-1a over 32 bit words
  la a0, __data_start
  la a1, __state_end
  li a2, 0x811c9dc5
  li a3, 0x01000193
1:
  lw t0, 0(a0)
  xor a2, a2, t0
  mul a2, a2, a3
  addi a0, a0, 4
  bne a0, a1, 1b

  // tohost: (exit code << 1) | 1, which drops the top bit. The checksum mixes
  // upwards only, so fold its upper half into the lower one first
  SRL32 t0, a2, 16
  xor a2, a2, t0
  slli a2, a2, 1
  ori a2, a2, 1
  li t0, TOHOST
  sw a2, 0(t0)
2:
  j 2b
