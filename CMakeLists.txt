# TODO: check https://github.com/aminya/project_options

# 3.20: first version that knows C++23 (CMAKE_CXX_STANDARD 23)
cmake_minimum_required(VERSION 3.20)
project(mach-v LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Options ---

option(PRINT_ASM "Print the executed instructions" OFF)
option(PRINT_RW "Print register reads and writes" OFF)
option(NO_MMU "No virtual addressing, simple access checking" OFF)

# VLEN (bits) of the simulated hart, fixed at compile time. Programs for the V
# extension (e.g. riscv-vector-tests) have to be built for the same VLEN.
set(VLEN 128 CACHE STRING "RISC-V V extension VLEN in bits (power of 2, 64-65536)")

# Profile-Guided Optimization, see scripts/pgo.sh
#   OFF      - Don't use
#   GENERATE - Instrument the simulator to generate a profile
#   USE      - Use the generated profile for compilation
set(PGO "OFF" CACHE STRING "PGO mode: OFF, GENERATE, or USE")
set_property(CACHE PGO PROPERTY STRINGS OFF GENERATE USE)
string(TOUPPER "${PGO}" PGO)

option(ENABLE_CLANG_TIDY "Enable clang-tidy" OFF)
option(ENABLE_CPPCHECK "Enable Cppcheck static analysis" OFF)

# --- Static analysis ---

if(ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE clang-tidy REQUIRED)
    set(CMAKE_CXX_CLANG_TIDY ${CLANG_TIDY_EXE} --warnings-as-errors=*)
endif()

if(ENABLE_CPPCHECK)
    include(cmake/cppcheck.cmake)
endif()

# --- Compile options ---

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

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    include(cmake/gcc.cmake)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    include(cmake/llvm.cmake)
else()
    message(FATAL_ERROR "Unsupported compiler: ${CMAKE_CXX_COMPILER_ID}")
endif()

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

# --- Third party ---

add_subdirectory(thirdparty)

# --- Simulator ---

# Only for the simulator itself, not for the third party libraries above
add_compile_definitions(VLEN=${VLEN})
if(PRINT_ASM)
    add_compile_definitions(PRINT_ASM)
endif()
if(PRINT_RW)
    add_compile_definitions(PRINT_RW)
endif()
if(NO_MMU)
    add_compile_definitions(NO_MMU)
endif()

add_subdirectory(src)
