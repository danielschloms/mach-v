# Vector architecture tests (V, VLEN 128), about 1200 programs. Included by
# CMakeLists.txt. generate.py generates their sources now, as the tests are not
# known before, and builds the ELFs like the others.
# Tests: <test>_act_int, and _act_jitO0 for a few, e.g. Zve64x-vadd.vv-00_act_int.

set(VECTOR_SUITES V Zve32x Zve32f Zve64x Zve64f Zve64d)
set(VECTOR_DIR ${CMAKE_CURRENT_BINARY_DIR}/vector)
list(JOIN VECTOR_SUITES "," VECTOR_SUITE_LIST)
set(GENERATE_VECTOR ${CMAKE_CURRENT_SOURCE_DIR}/generate.py --vector --xlen ${XLEN}
    --suites ${VECTOR_SUITE_LIST} --output ${VECTOR_DIR} --venv ${CMAKE_CURRENT_BINARY_DIR}/venv)

message(STATUS "riscv-arch-test: generating the vector tests")
execute_process(COMMAND ${GENERATE_VECTOR} --sources-only COMMAND_ERROR_IS_FATAL ANY)
# The generator script and the submodule decide which tests there are
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/generate.py)

# The JIT needs minutes and up to 5 GB for one of these programs. It translates
# all vector instructions in the same way, to a call of the function that the
# interpreter uses too, so it only runs small programs for the kinds of operands:
# vector, x and f registers, immediate, memory, result in an x register.
set(VECTOR_JIT_TESTS
    Zve64x-vadd.vi-00 Zve64x-vadd.vx-00 Zve64x-vid.v-00 Zve64x-vmv8r.v-00
    Zve64x-vle8.v-00 Zve64x-vle16ff.v-00 Zve64x-vs1r.v-00 Zve64x-vluxei32.v-00
    Zve64x-vcpop.m-00 Zve64x-vmv.x.s-00 Zve64x-vmv.s.x-00 Zve64d-vfmv.v.f-00)

file(GLOB SOURCES ${VECTOR_DIR}/tests/rv${XLEN}i/*/*.S)
if(NOT SOURCES)
    message(FATAL_ERROR "No vector tests in ${VECTOR_DIR}/tests")
endif()
foreach(SOURCE ${SOURCES})
    get_filename_component(NAME ${SOURCE} NAME_WLE)
    get_filename_component(SUITE_DIR ${SOURCE} DIRECTORY)
    get_filename_component(SUITE ${SUITE_DIR} NAME)
    set(ELF ${VECTOR_DIR}/mach-v/elfs/rv${XLEN}i/${SUITE}/${NAME}.elf)
    add_arch_test(${NAME}_act_int ${SIMULATOR_INTERPRETED} --stop-on-trap ${ELF})
    if(NAME IN_LIST VECTOR_JIT_TESTS)
        add_arch_test(${NAME}_act_jitO0 ${SIMULATOR_JIT} -s -t 1 -O0 --stop-on-trap ${ELF})
        list(REMOVE_ITEM VECTOR_JIT_TESTS ${NAME})
    endif()
endforeach()
if(VECTOR_JIT_TESTS)
    message(FATAL_ERROR "Not in riscv-arch-test: ${VECTOR_JIT_TESTS}")
endif()

add_custom_target(arch_vector_tests ALL
    COMMAND ${GENERATE_VECTOR} --gcc ${CMAKE_C_COMPILER} --sail ${SAIL}
    COMMENT "Building the vector architecture tests"
    USES_TERMINAL VERBATIM)
# One after the other: both use all CPUs, and the same Python environment
add_dependencies(arch_vector_tests arch_tests)
