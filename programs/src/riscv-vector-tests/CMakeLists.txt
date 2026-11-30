# riscv-vector-tests (https://github.com/chipsalliance/riscv-vector-tests)
#
# The tests are generated in two stages, which replaces the provided Makefile:
#   1. Configure time: the generator writes the stage 1 assembly, one file per
#      test (stage1/<test>/<test>.S). This also defines the list of tests.
#   2. Build time, per test: stage 1 is compiled for spike and run on the
#      patched spike (pspike), which records the expected results. The merger
#      combines stage 1 and these results into the self-checking stage 2 test,
#      which is compiled for mach-v and run on both simulators.
#
# Requirements: go, spike (with headers and libraries, see SPIKE_INSTALL) and a
# host C++ compiler for pspike.
#
# The tests are only added for architectures with V or Zve*. VLEN is taken
# from Zvl<N>b (default 128) and has to match the VLEN of the simulator.

set(RVVT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/riscv-vector-tests)
set(RVVT_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR})

set(RVVT_PATTERN ".*" CACHE STRING
    "riscv-vector-tests: regex of the instructions to test, e.g. '^v[ls].+\\.v$'")
set(RVVT_SPLIT 5000 CACHE STRING
    "riscv-vector-tests: split tests after this many assembly lines (10000 can exceed the 1 MiB ROM of mach-v)")
set(RVVT_TESTFLOAT3_LEVEL 2 CACHE STRING
    "riscv-vector-tests: testfloat3 level (1 or 2) of FP tests")
set(RVVT_TIMEOUT 600 CACHE STRING
    "riscv-vector-tests: timeout of one test [s]")
set(SPIKE_INSTALL "" CACHE PATH
    "Spike installation (bin/spike, include/riscv, lib/libriscv.so), default: from spike in PATH or next to the compiler")

function(rvvt_skip REASON)
    message(STATUS "riscv-vector-tests: skipping (${REASON})")
endfunction()

# --- Target architecture ---

set(HAS_VECTOR FALSE)
set(HAS_VECTOR_FP FALSE)
foreach(EXT ${ARCH_EXTENSIONS})
    if(EXT STREQUAL "v" OR EXT MATCHES "^zve(32|64)[xfd]$")
        set(HAS_VECTOR TRUE)
    endif()
    # V implies Zve64d, Zve*f/d have FP
    if(EXT STREQUAL "v" OR EXT MATCHES "^zve(32|64)[fd]$")
        set(HAS_VECTOR_FP TRUE)
    endif()
endforeach()
if(NOT HAS_VECTOR)
    rvvt_skip("${RISCV_ARCH} has neither V nor Zve*")
    return()
endif()

string(TOLOWER "${RISCV_ARCH}" RVVT_ARCH_LOWER)
string(REGEX REPLACE "^rv(32|64).*$" "\\1" RVVT_XLEN "${RVVT_ARCH_LOWER}")

# VLEN: the largest Zvl<N>b. Zvl<N>b is optional, without it VLEN is 128, which
# is then also given to spike (the generated tests depend on VLEN).
set(RVVT_VLEN 0)
foreach(EXT ${ARCH_EXTENSIONS})
    if(EXT MATCHES "^zvl([0-9]+)b$" AND CMAKE_MATCH_1 GREATER RVVT_VLEN)
        set(RVVT_VLEN ${CMAKE_MATCH_1})
    endif()
endforeach()
if(RVVT_VLEN EQUAL 0)
    set(RVVT_VLEN 128)
    set(SPIKE_ISA "${RISCV_ARCH}_zvl${RVVT_VLEN}b")
else()
    set(SPIKE_ISA "${RISCV_ARCH}")
endif()

if(HAS_VECTOR_FP)
    set(RVVT_INTEGER false)
else()
    set(RVVT_INTEGER true)
endif()

# The simulator's VLEN is fixed at compile time, see VLEN in ../CMakeLists.txt
get_filename_component(SIMULATOR_BUILD_DIR ${SIMULATOR_JIT} DIRECTORY)
get_filename_component(SIMULATOR_BUILD_DIR ${SIMULATOR_BUILD_DIR} DIRECTORY)
if(EXISTS ${SIMULATOR_BUILD_DIR}/CMakeCache.txt)
    file(STRINGS ${SIMULATOR_BUILD_DIR}/CMakeCache.txt SIMULATOR_VLEN REGEX "^VLEN:")
    string(REGEX REPLACE "^VLEN:[A-Z]+=" "" SIMULATOR_VLEN "${SIMULATOR_VLEN}")
    if(SIMULATOR_VLEN AND NOT SIMULATOR_VLEN EQUAL RVVT_VLEN)
        message(WARNING "riscv-vector-tests: the tests are for VLEN=${RVVT_VLEN}, but the simulator "
                        "(${SIMULATOR_BUILD_DIR}) has VLEN=${SIMULATOR_VLEN}. Build it with "
                        "scripts/tvbuild.sh --vlen ${RVVT_VLEN}.")
        rvvt_skip("VLEN mismatch")
        return()
    endif()
endif()

# --- Tools ---

find_program(GO_EXECUTABLE go)
if(NOT GO_EXECUTABLE)
    rvvt_skip("go not found")
    return()
endif()

if(SPIKE_INSTALL)
    find_program(SPIKE_EXECUTABLE spike HINTS ${SPIKE_INSTALL}/bin NO_DEFAULT_PATH)
else()
    # PATH, or the installation of the RISC-V compiler (often installed together)
    get_filename_component(COMPILER_BIN_DIR ${CMAKE_C_COMPILER} DIRECTORY)
    find_program(SPIKE_EXECUTABLE spike HINTS ${COMPILER_BIN_DIR})
    if(SPIKE_EXECUTABLE)
        get_filename_component(SPIKE_INSTALL ${SPIKE_EXECUTABLE} DIRECTORY)
        get_filename_component(SPIKE_INSTALL ${SPIKE_INSTALL} DIRECTORY)
    endif()
endif()
if(NOT SPIKE_EXECUTABLE OR NOT EXISTS ${SPIKE_INSTALL}/include/riscv)
    rvvt_skip("spike with headers not found, set SPIKE_INSTALL")
    return()
endif()

# pspike runs on the host, so it can't use the (cross) compiler of this project
find_program(HOST_CXX NAMES c++ g++ clang++)
if(NOT HOST_CXX)
    rvvt_skip("no host C++ compiler for pspike")
    return()
endif()

# riscv-test-env: the bundled submodule, or the same environment of riscv-tests
set(RVVT_ENV_DIR ${RVVT_DIR}/env/riscv-test-env/p)
if(NOT EXISTS ${RVVT_ENV_DIR}/riscv_test.h)
    set(RVVT_ENV_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-tests/riscv-tests/env/p)
endif()

message(STATUS "riscv-vector-tests: VLEN=${RVVT_VLEN} XLEN=${RVVT_XLEN} integer only=${RVVT_INTEGER} "
               "pattern='${RVVT_PATTERN}', spike ${SPIKE_EXECUTABLE} --isa=${SPIKE_ISA}")

# --- Stage 1 generation (configure time) ---

set(GENERATOR ${RVVT_BUILD_DIR}/tools/generator)
set(MERGER ${RVVT_BUILD_DIR}/tools/merger)
set(PSPIKE ${RVVT_BUILD_DIR}/tools/pspike)
set(STAGE1_DIR ${RVVT_BUILD_DIR}/stage1)

# Regenerate if anything the generator depends on changed
file(GLOB_RECURSE GENERATOR_SOURCES CONFIGURE_DEPENDS
    ${RVVT_DIR}/*.go ${RVVT_DIR}/configs/*.toml ${RVVT_DIR}/go.mod)
set(GENERATOR_HASH_INPUT "${RVVT_VLEN};${RVVT_XLEN};${RISCV_ARCH};${RVVT_INTEGER};${RVVT_PATTERN};${RVVT_SPLIT};${RVVT_TESTFLOAT3_LEVEL}")
foreach(FILE ${GENERATOR_SOURCES})
    file(SHA1 ${FILE} FILE_HASH)
    string(APPEND GENERATOR_HASH_INPUT ";${FILE_HASH}")
endforeach()
string(SHA1 GENERATOR_HASH "${GENERATOR_HASH_INPUT}")

set(GENERATOR_STAMP ${RVVT_BUILD_DIR}/generated.stamp)
set(GENERATED_HASH "")
if(EXISTS ${GENERATOR_STAMP})
    file(READ ${GENERATOR_STAMP} GENERATED_HASH)
endif()

if(NOT GENERATED_HASH STREQUAL GENERATOR_HASH)
    message(STATUS "riscv-vector-tests: generating stage 1")
    foreach(TOOL generator merger)
        if(TOOL STREQUAL "generator")
            set(GO_PACKAGE .)
        else()
            set(GO_PACKAGE merger/merger.go)
        endif()
        execute_process(
            COMMAND ${GO_EXECUTABLE} build -o ${RVVT_BUILD_DIR}/tools/${TOOL} ${GO_PACKAGE}
            WORKING_DIRECTORY ${RVVT_DIR}
            RESULT_VARIABLE RESULT
        )
        if(NOT RESULT EQUAL 0)
            message(FATAL_ERROR "riscv-vector-tests: building the ${TOOL} failed")
        endif()
    endforeach()

    file(REMOVE_RECURSE ${STAGE1_DIR} ${RVVT_BUILD_DIR}/stage1_flat)
    # The generator writes Makefrag (the list of tests) to its working directory
    execute_process(
        COMMAND ${GENERATOR}
            -VLEN ${RVVT_VLEN} -XLEN ${RVVT_XLEN} -split=${RVVT_SPLIT}
            -integer=${RVVT_INTEGER} -pattern=${RVVT_PATTERN}
            -testfloat3level=${RVVT_TESTFLOAT3_LEVEL} -repeat=1
            -stage1output ${RVVT_BUILD_DIR}/stage1_flat/
            -configs ${RVVT_DIR}/configs/ -march ${RISCV_ARCH}
        WORKING_DIRECTORY ${RVVT_BUILD_DIR}
        RESULT_VARIABLE RESULT
        OUTPUT_QUIET
    )
    if(NOT RESULT EQUAL 0)
        message(FATAL_ERROR "riscv-vector-tests: generating stage 1 failed")
    endif()

    # One directory per test, as the merger merges all files of a directory
    file(GLOB GENERATED_FILES ${RVVT_BUILD_DIR}/stage1_flat/*.S)
    foreach(FILE ${GENERATED_FILES})
        get_filename_component(NAME ${FILE} NAME_WE)
        file(MAKE_DIRECTORY ${STAGE1_DIR}/${NAME})
        file(RENAME ${FILE} ${STAGE1_DIR}/${NAME}/${NAME}.S)
    endforeach()
    file(REMOVE_RECURSE ${RVVT_BUILD_DIR}/stage1_flat)
    file(WRITE ${GENERATOR_STAMP} "${GENERATOR_HASH}")
endif()

file(GLOB TEST_DIRS LIST_DIRECTORIES true ${STAGE1_DIR}/*)
set(RVVT_TESTS "")
foreach(DIR ${TEST_DIRS})
    get_filename_component(NAME ${DIR} NAME)
    list(APPEND RVVT_TESTS ${NAME})
endforeach()
list(LENGTH RVVT_TESTS N_TESTS)
message(STATUS "riscv-vector-tests: adding ${N_TESTS} tests")

# --- Stage 2 (build time) ---

add_custom_command(
    OUTPUT ${PSPIKE}
    COMMAND ${HOST_CXX} -std=c++17 -O2 -I${SPIKE_INSTALL}/include -L${SPIKE_INSTALL}/lib
            ${RVVT_DIR}/pspike/pspike.cc -lriscv -lfesvr -Wl,-rpath,${SPIKE_INSTALL}/lib
            -o ${PSPIKE}
    DEPENDS ${RVVT_DIR}/pspike/pspike.cc
    COMMENT "riscv-vector-tests: building pspike"
)

# Same options as the provided Makefile
set(RVVT_GCC_OPTIONS
    -static -mcmodel=medany -fvisibility=hidden -nostdlib -nostartfiles
    -DENTROPY=0xdeadbeef -DLFSR_BITS=9 -fno-tree-loop-distribute-patterns
)
set(RVVT_INCLUDES -I${RVVT_ENV_DIR} -I${RVVT_DIR}/macros/general)

foreach(NAME ${RVVT_TESTS})
    set(STAGE1_SOURCE ${STAGE1_DIR}/${NAME}/${NAME}.S)
    set(STAGE1_BIN ${RVVT_BUILD_DIR}/stage1_bin/${NAME})
    set(PATCH_DIR ${RVVT_BUILD_DIR}/patch/${NAME})
    set(STAGE2_DIR ${RVVT_BUILD_DIR}/stage2/${NAME})
    set(STAGE2_SOURCE ${STAGE2_DIR}/${NAME}.S)

    # Stage 1, linked for spike
    add_custom_command(
        OUTPUT ${STAGE1_BIN}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${RVVT_BUILD_DIR}/stage1_bin
        COMMAND ${CMAKE_C_COMPILER} -march=${RISCV_ARCH} -mabi=${RISCV_ABI} ${RVVT_GCC_OPTIONS}
                ${RVVT_INCLUDES} -T${RVVT_ENV_DIR}/link.ld ${STAGE1_SOURCE} -o ${STAGE1_BIN}
        DEPENDS ${STAGE1_SOURCE}
        COMMENT "riscv-vector-tests: stage 1 ${NAME}"
    )
    # Expected results, recorded on spike, merged into stage 2
    add_custom_command(
        OUTPUT ${STAGE2_SOURCE}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${PATCH_DIR}
        # Not VERBATIM, so that the shell redirects the output
        COMMAND ${PSPIKE} --isa=${SPIKE_ISA} ${STAGE1_BIN} > ${PATCH_DIR}/${NAME}.patch
        COMMAND ${MERGER} -stage1output ${STAGE1_DIR}/${NAME} -stage2output ${STAGE2_DIR}
                -stage2patch ${PATCH_DIR}
        DEPENDS ${PSPIKE} ${STAGE1_BIN} ${MERGER}
        COMMENT "riscv-vector-tests: stage 2 ${NAME}"
    )

    # Stage 2, linked for mach-v, as riscv-tests
    set(TEST ${NAME}_rvv)
    add_executable(${TEST} ${STAGE2_SOURCE})
    target_compile_options(${TEST} PRIVATE ${RVVT_GCC_OPTIONS} ${RVVT_INCLUDES})
    target_link_options(${TEST} PRIVATE
        "-nostartfiles"
        "-nostdlib"
        "-T${LDSCRIPT_NO_GP}"
    )
    foreach(SIMULATOR jit int)
        if(SIMULATOR STREQUAL "jit")
            set(SIMULATOR_EXECUTABLE ${SIMULATOR_JIT})
        else()
            set(SIMULATOR_EXECUTABLE ${SIMULATOR_INTERPRETED})
        endif()
        add_test(NAME ${TEST}_${SIMULATOR}
            COMMAND ${SIMULATOR_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/${TEST}
            WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        )
        set_tests_properties(${TEST}_${SIMULATOR} PROPERTIES
            TIMEOUT ${RVVT_TIMEOUT}
            LABELS "riscv-vector-tests"
        )
    endforeach()
endforeach()
