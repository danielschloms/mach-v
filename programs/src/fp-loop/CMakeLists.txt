# Without F and D, this would measure the software floating point of the
# compiler. The QEMU builds can't run on the simulator.
if(QEMU OR NOT "d" IN_LIST ARCH_EXTENSIONS)
    return()
endif()

# Repetitions of the loop with 1024 steps, for about 1 s on the simulator
set(REPETITIONS 40000)

# Adds program fp_<operation>_<type>. EXPECTED: the result on the host's FPU
function(add_fp_loop OPERATION TYPE EXPECTED)
    string(TOLOWER fp_${OPERATION}_${TYPE} NAME)
    add_executable(${NAME} fp_loop.c)
    target_compile_definitions(${NAME} PRIVATE
        ${OPERATION} TYPE=${TYPE} REPETITIONS=${REPETITIONS} EXPECTED=${EXPECTED})
    # Only the instructions the source asks for: no fused multiply-add unless it
    # is written as one, and no call of sqrt() for errno
    target_compile_options(${NAME} PRIVATE -O2 -ffp-contract=off -fno-math-errno)
    link_bare_metal(${NAME} ${LDSCRIPT})
    add_disassembly(${NAME})
    add_simulator_tests(${NAME} ${NAME} --stop-on-trap)
endfunction()

add_fp_loop(ARITH double -0x1.0020201a0ffd7p+1)
add_fp_loop(ARITH float -0x1.00202p+1)
add_fp_loop(DIVSQRT double 0x1.96af26cda29e3p+0)
add_fp_loop(DIVSQRT float 0x1.96af28p+0)
add_fp_loop(FMA double 0x1.00000c1425233p+2)
add_fp_loop(FMA float 0x1.00000cp+2)
