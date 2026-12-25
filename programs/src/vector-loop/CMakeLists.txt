# The loops use float, and the runtime is linked for the hard-float ABI. The
# QEMU builds can't run on the simulator.
if(QEMU OR NOT "d" IN_LIST ARCH_EXTENSIONS)
    return()
endif()

# Only these programs need V, so RISCV_ARCH does not have to contain it
set(VECTOR_ARCH ${RISCV_ARCH})
if(NOT "v" IN_LIST ARCH_EXTENSIONS)
    string(APPEND VECTOR_ARCH _v)
endif()

# Adds program vec_<kernel>. REPETITIONS: for up to 1 s on the simulator
function(add_vector_loop KERNEL REPETITIONS)
    string(TOLOWER vec_${KERNEL} NAME)
    add_executable(${NAME} vector_loop.c)
    target_compile_definitions(${NAME} PRIVATE ${KERNEL} REPETITIONS=${REPETITIONS})
    # Only the vector instructions the source asks for: the scalar version, which
    # gives the expected result, stays scalar
    target_compile_options(${NAME} PRIVATE
        -march=${VECTOR_ARCH} -O2 -fno-tree-vectorize -ffp-contract=off)
    link_bare_metal(${NAME} ${LDSCRIPT})
    add_disassembly(${NAME})
    add_simulator_tests(${NAME} ${NAME} --stop-on-trap)
endfunction()

add_vector_loop(MEMCPY 40000)
add_vector_loop(SAXPY 40000)
add_vector_loop(DOT 40000)
add_vector_loop(MATMUL 1000)
add_vector_loop(MIXED 40000)
