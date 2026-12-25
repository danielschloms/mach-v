# RISC-V architecture tests (riscv-arch-test, framework ACT4). generate.py lets
# Sail compute the expected results and builds self-checking ELFs, which exit
# through tohost with 0, or print the failed check and exit with 1.
# The vector tests are a separate option (vector.cmake).
# Tests: <test>_act_{int,jit,jitO0}, e.g. I-add-00_act_jit.

set(ARCH_TEST_DIR ${CMAKE_CURRENT_SOURCE_DIR}/riscv-arch-test)
if(NOT EXISTS ${ARCH_TEST_DIR}/framework)
    message(FATAL_ERROR "The submodule is missing: "
                        "git submodule update --init --depth 1 tests/arch-test/riscv-arch-test")
endif()
find_program(SAIL sail_riscv_sim HINTS ${PROJECT_SOURCE_DIR}/../tools/sail/bin)
if(NOT SAIL)
    message(FATAL_ERROR "sail_riscv_sim is missing: run tests/arch-test/get-sail.sh")
endif()

string(REGEX MATCH "^rv(32|64)" XLEN_MATCH "${RISCV_ARCH}")
set(XLEN ${CMAKE_MATCH_1})

# The unprivileged suites Mach-V can pass. Left out: Zicntr (no counters yet,
# TASKS T5.2) and Zmmul (its tests are also in M). Zicclsm: misaligned loads
# and stores.
set(SUITES I M Zaamo Zalrsc Zca Zcd F D Zicsr Zifencei Zicclsm)
if(XLEN EQUAL 32)
    list(APPEND SUITES Zcf)
endif()

# Fails if the simulator does not reach the tohost exit with code 0. The
# programs have no trap handler and would start again at a trap, so they run
# with --stop-on-trap.
function(add_arch_test NAME)
    add_test(NAME ${NAME} COMMAND ${ARGN})
    set_tests_properties(${NAME} PROPERTIES
        TIMEOUT 120 PASS_REGULAR_EXPRESSION "Writing to host, code 0\n")
endfunction()

foreach(SUITE ${SUITES})
    file(GLOB SOURCES CONFIGURE_DEPENDS ${ARCH_TEST_DIR}/tests/rv${XLEN}i/${SUITE}/*.S)
    # Misaligned accesses of an extension Mach-V does not have
    list(FILTER SOURCES EXCLUDE REGEX "/ZicclsmZilx-")
    if(NOT SOURCES)
        message(FATAL_ERROR "riscv-arch-test has no tests for ${SUITE}")
    endif()

    foreach(SOURCE ${SOURCES})
        # NAME_WLE: the names have dots, as in F-fadd.s-00
        get_filename_component(NAME ${SOURCE} NAME_WLE)
        set(ELF ${CMAKE_CURRENT_BINARY_DIR}/mach-v/elfs/rv${XLEN}i/${SUITE}/${NAME}.elf)

        add_arch_test(${NAME}_act_int ${SIMULATOR_INTERPRETED} --stop-on-trap ${ELF})
        if(NOT SUITE MATCHES "^[FD]$")
            add_arch_test(${NAME}_act_jit ${SIMULATOR_JIT} -s -t 1 --stop-on-trap ${ELF})
            continue()
        endif()

        # GCC needs 10 s and more for one of these programs. The first of an
        # instruction (-00) has all registers and rounding modes, the others
        # only more operands, for code that both simulators share. So only the
        # first ones run by default, at -O0. All of them, at the default level:
        # ctest -C full
        if(NAME MATCHES "-00$")
            add_arch_test(${NAME}_act_jitO0 ${SIMULATOR_JIT} -s -t 1 -O0 --stop-on-trap ${ELF})
        endif()
        add_test(NAME ${NAME}_act_jit CONFIGURATIONS full
            COMMAND ${SIMULATOR_JIT} -s -t 1 --stop-on-trap ${ELF})
        # Up to 1.6 GB each: half as many at a time
        set_tests_properties(${NAME}_act_jit PROPERTIES
            TIMEOUT 300 PROCESSORS 2 PASS_REGULAR_EXPRESSION "Writing to host, code 0\n")
    endforeach()
endforeach()

# Open bug (TASKS T5.5): the test changes its own code
set_tests_properties(Zifencei-fence.i-00_act_jit Zifencei-fence.i-00_act_int
    PROPERTIES LABELS known_bug)

# Runs every time, the framework only builds what changed
list(JOIN SUITES "," SUITE_LIST)
add_custom_target(arch_tests ALL
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/generate.py --xlen ${XLEN} --suites ${SUITE_LIST}
            --gcc ${CMAKE_C_COMPILER} --sail ${SAIL} --output ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "Building the RISC-V architecture tests"
    USES_TERMINAL VERBATIM)

option(ARCH_VECTOR_TESTS "Also build the vector architecture tests" OFF)
if(ARCH_VECTOR_TESTS)
    include(vector.cmake)
else()
    message(STATUS "riscv-arch-test: skipping the vector tests (ARCH_VECTOR_TESTS=OFF)")
endif()
