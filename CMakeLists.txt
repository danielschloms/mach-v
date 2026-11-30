# --- General project settings ---

# TODO: check https://github.com/aminya/project_options

cmake_minimum_required(VERSION 3.16)
project(
    mach-v
    LANGUAGES C CXX
)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 23)

# --- Static analysis ---

include(cmake/cppcheck.cmake)

option(ENABLE_CLANG_TIDY "Enable clang-tidy" OFF)

if(ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE
        NAMES clang-tidy
        REQUIRED
    )

    set(CMAKE_CXX_CLANG_TIDY
        "${CLANG_TIDY_EXE};--warnings-as-errors=*"
    )
endif()

# --- Common compile options ---

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    add_compile_options(
        -O3
        -ffast-math
        -march=native
        -mtune=native
    )
endif()

add_compile_options(
    -Wall
    -Wextra
    -Wpedantic
    -Wswitch-default
    -Werror
    -fno-exceptions
    -fno-rtti
)

# --- Compiler specialization ---

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    include(cmake/gcc.cmake)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    include(cmake/llvm.cmake)
else()
    message(FATAL_ERROR "Unsupported compiler: ${CMAKE_CXX_COMPILER_ID}")
endif()

# --- Third party ---

find_path(LIBGCCJIT_INCLUDE libgccjit.h
    PATHS /usr/lib/gcc/x86_64-linux-gnu/*/include
)

add_subdirectory(thirdparty)

set(THIRDPARTY_DIR ${PROJECT_SOURCE_DIR}/thirdparty)
set(PROJECT_INCLUDE ${PROJECT_SOURCE_DIR}/include)
set(ELFIO_INCLUDE ${THIRDPARTY_DIR}/ELFIO)
set(RAYLIB_INCLUDE ${THIRDPARTY_DIR}/raylib/src)
set(SOFTFLOAT_INCLUDE ${THIRDPARTY_DIR}/softfloat/berkeley-softfloat-3/source/include)

# --- PGO ---

# Profile-Guided Optimization:
# See scripts/pgo.sh
# OFF       - Don't use
# GENERATE  - Instrument programs to generate a profile afterwards
# USE       - Use generated profile for compilation
set(PGO "OFF" CACHE STRING "PGO mode: OFF, GENERATE, or USE")
set_property(CACHE PGO PROPERTY STRINGS OFF GENERATE USE)
# Normalize to uppercase
string(TOUPPER "${PGO}" PGO)

if(PGO STREQUAL "GENERATE")
    add_compile_options(-fprofile-generate)
    add_link_options(-fprofile-generate)
elseif(PGO STREQUAL "USE")
    # -fprofile-partial-training keeps code outside the training set from being
    # treated as never-executed, which is appropriate since the emulator must
    # remain correct for workloads other than the embench-iot training set
    add_compile_options(
        -fprofile-use
        -fprofile-partial-training
        -Wno-missing-profile
    )
endif()

# --- Vector extension ---

# VLEN (bits) of the simulated hart, fixed at compile time. Programs for the V
# extension (e.g. riscv-vector-tests) have to be built for the same VLEN.
set(VLEN 128 CACHE STRING "RISC-V V extension VLEN in bits (power of 2, 64-65536)")
add_compile_definitions(VLEN=${VLEN})

add_subdirectory(src)
