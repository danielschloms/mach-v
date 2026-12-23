// What the architecture tests need from Mach-V: end the program, print a
// string. Sail, which computes the expected results, has its own versions
// (tests/env/sail_macros.h).

#ifndef RVMODEL_MACROS_H
#define RVMODEL_MACROS_H

// STANDARD_SM_SUPPORTED is not defined: it would set up trap handlers, and
// Mach-V has no traps yet (TASKS T5.1).

// The tests are straight-line code. The JIT only compiles code that runs again,
// so every test runs this many times.
#define PASSES 3

#define RVMODEL_DATA_SECTION                                                   \
    .pushsection .rvmodel_data, "aw", @progbits;                               \
    .balign 4;                                                                 \
    passes_done: .word 0;                                                      \
    .popsection

// Writes (exit_code << 1) | 1 to tohost, which is at 0x80000000 sign extended
#define TOHOST_EXIT(EXIT_CODE)                                                 \
    li t0, -0x80000000;                                                        \
    li t1, ((EXIT_CODE) << 1) | 1;                                             \
    sw t1, 0(t0)

// A passed test starts again from the entry point until all passes are done
#define RVMODEL_HALT_PASS                                                      \
    la t0, passes_done;                                                        \
    lw t1, 0(t0);                                                              \
    addi t1, t1, 1;                                                            \
    sw t1, 0(t0);                                                              \
    li t2, PASSES;                                                             \
    beq t1, t2, halt_pass_exit;                                                \
    la t0, rvtest_entry_point;                                                 \
    jr t0;                                                                     \
halt_pass_exit:                                                                \
    TOHOST_EXIT(0)

#define RVMODEL_HALT_FAIL TOHOST_EXIT(1)

// Semihosting SYS_WRITE0 (a0 = 4, a1 = string). Only the temporary registers
// may change, so a0 and a1 are restored.
#define RVMODEL_IO_WRITE_STR(R1, R2, R3, STR_PTR)                              \
    mv R1, a0;                                                                 \
    mv R2, a1;                                                                 \
    mv a1, STR_PTR;                                                            \
    li a0, 4;                                                                  \
    .option push;                                                              \
    .option norvc;                                                             \
    slli zero, zero, 0x1f;                                                     \
    ebreak;                                                                    \
    srai zero, zero, 7;                                                        \
    .option pop;                                                               \
    mv a0, R1;                                                                 \
    mv a1, R2

#endif
