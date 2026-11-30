set(ISA_TEST_DIR ${CMAKE_CURRENT_SOURCE_DIR}/riscv-tests/isa)
set(ISA_MACRO_DIR ${ISA_TEST_DIR}/macros/scalar)
set(ISA_P_ENV_DIR ${CMAKE_CURRENT_SOURCE_DIR}/riscv-tests/env/p)
# Patched copies of tests that don't work on the simulator as is, as
# patches/<suite>/<test>.S. See the header of each patch for the reason.
set(ISA_PATCH_DIR ${CMAKE_CURRENT_SOURCE_DIR}/patches)

# --- Target architecture ---

# Parse a RISC-V ISA string into a list of lowercase extensions, e.g.
# rv32imf_zicsr_zifencei -> i;m;f;zicsr;zifencei. G is expanded.
function(riscv_arch_extensions ARCH OUT_VAR)
    string(TOLOWER "${ARCH}" ARCH)
    if(NOT ARCH MATCHES "^rv(32|64)([a-z]*)(_.*)?$")
        message(FATAL_ERROR "Invalid RISC-V architecture string '${ARCH}'")
    endif()
    set(SINGLE_LETTER "${CMAKE_MATCH_2}")
    set(MULTI_LETTER "${CMAKE_MATCH_3}")

    string(REGEX MATCHALL "[a-z]" EXTENSIONS "${SINGLE_LETTER}")
    if("g" IN_LIST EXTENSIONS)
        # G is shorthand for IMAFD_Zicsr_Zifencei
        list(REMOVE_ITEM EXTENSIONS g)
        list(APPEND EXTENSIONS i m a f d zicsr zifencei)
    endif()

    string(REPLACE "_" ";" MULTI_LETTER "${MULTI_LETTER}")
    list(APPEND EXTENSIONS ${MULTI_LETTER})
    list(REMOVE_ITEM EXTENSIONS "")
    list(REMOVE_DUPLICATES EXTENSIONS)
    set(${OUT_VAR} "${EXTENSIONS}" PARENT_SCOPE)
endfunction()

riscv_arch_extensions("${RISCV_ARCH}" ARCH_EXTENSIONS)
message(STATUS "riscv-tests: ${RISCV_ARCH} -> extensions ${ARCH_EXTENSIONS}")

# Sets OUT_VAR to TRUE if the target architecture has all given extensions
function(arch_has OUT_VAR)
    foreach(EXT ${ARGN})
        if(NOT EXT IN_LIST ARCH_EXTENSIONS)
            set(${OUT_VAR} FALSE PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(${OUT_VAR} TRUE PARENT_SCOPE)
endfunction()

# --- Test suites ---

# Add one test executable, run on both the JIT and the interpreted simulator
function(add_isa_test SOURCE SUITE)
    get_filename_component(NAME ${SOURCE} NAME_WE)
    set(TEST ${NAME}_${SUITE})
    add_executable(${TEST} ${SOURCE})
    target_include_directories(${TEST} PRIVATE
        ${ISA_MACRO_DIR}
        ${ISA_P_ENV_DIR}
    )
    target_link_options(${TEST} PRIVATE
        "-nostartfiles"
        "-nostdlib"
        "-T${LDSCRIPT_NO_GP}"
    )
    add_custom_command(TARGET ${TEST}
        POST_BUILD
        COMMAND ${CMAKE_OBJDUMP} -D ${TEST} > ${TEST}_dump.txt
    )
    add_test(NAME ${TEST}_jit
        COMMAND ${SIMULATOR_JIT} ${CMAKE_CURRENT_BINARY_DIR}/${TEST}
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
    )
    add_test(NAME ${TEST}_int
        COMMAND ${SIMULATOR_INTERPRETED} ${CMAKE_CURRENT_BINARY_DIR}/${TEST}
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
    )
endfunction()

# add_isa_suite(<suite> REQUIRES <ext>... [TEST_REQUIRES <test> <ext>]...)
#
# Add all tests of isa/<suite> if the target architecture has all extensions
# after REQUIRES. Each TEST_REQUIRES pair names a single test that is only added
# if the architecture additionally has the given extension. Tests with a patch
# in patches/<suite>/<test>.S are built from the patch instead.
function(add_isa_suite SUITE)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "REQUIRES;TEST_REQUIRES")

    arch_has(HAS_SUITE ${ARG_REQUIRES})
    if(NOT HAS_SUITE)
        message(STATUS "riscv-tests: skipping ${SUITE} (requires ${ARG_REQUIRES})")
        return()
    endif()

    file(GLOB SOURCES CONFIGURE_DEPENDS ${ISA_TEST_DIR}/${SUITE}/*.S)

    set(SKIPPED "")
    while(ARG_TEST_REQUIRES)
        list(POP_FRONT ARG_TEST_REQUIRES TEST EXT)
        arch_has(HAS_TEST ${EXT})
        if(NOT HAS_TEST)
            list(FILTER SOURCES EXCLUDE REGEX "/${TEST}\\.S$")
            list(APPEND SKIPPED "${TEST} (requires ${EXT})")
        endif()
    endwhile()

    set(PATCHED "")
    foreach(SOURCE ${SOURCES})
        get_filename_component(NAME ${SOURCE} NAME)
        set(PATCH ${ISA_PATCH_DIR}/${SUITE}/${NAME})
        if(EXISTS ${PATCH})
            set(SOURCE ${PATCH})
            get_filename_component(NAME ${NAME} NAME_WE)
            list(APPEND PATCHED ${NAME})
        endif()
        add_isa_test(${SOURCE} ${SUITE})
    endforeach()

    list(LENGTH SOURCES N_TESTS)
    set(SKIP_INFO "")
    if(SKIPPED)
        list(JOIN SKIPPED ", " SKIP_INFO)
        set(SKIP_INFO ", skipping ${SKIP_INFO}")
    endif()
    if(PATCHED)
        list(JOIN PATCHED ", " PATCH_INFO)
        set(SKIP_INFO "${SKIP_INFO}, patched ${PATCH_INFO}")
    endif()
    message(STATUS "riscv-tests: adding ${SUITE} (${N_TESTS} tests${SKIP_INFO})")
endfunction()

# Suites of the extensions supported by the simulator
add_isa_suite(rv32ui REQUIRES i TEST_REQUIRES fence_i zifencei)
add_isa_suite(rv32um REQUIRES m)
add_isa_suite(rv32uc REQUIRES c)
add_isa_suite(rv32uf REQUIRES f)
