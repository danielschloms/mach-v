# TODO: check https://github.com/aminya/project_options

cmake_minimum_required(VERSION 3.16)
project(
    mach-v
    LANGUAGES C CXX
)

include(cmake/utility.cmake)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
set(CMAKE_EXPORT_COMPILE_COMMANDS On)
set(CMAKE_CXX_STANDARD 23)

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

find_path(LIBGCCJIT_INCLUDE libgccjit.h
    PATHS /usr/lib/gcc/x86_64-linux-gnu/*/include
)

add_subdirectory(thirdparty)

set(THIRDPARTY_DIR ${PROJECT_SOURCE_DIR}/thirdparty)
set(PROJECT_INCLUDE ${PROJECT_SOURCE_DIR}/include)
set(ELFIO_INCLUDE ${THIRDPARTY_DIR}/ELFIO)
set(RAYLIB_INCLUDE ${THIRDPARTY_DIR}/raylib/src)
set(SOFTFLOAT_INCLUDE ${THIRDPARTY_DIR}/softfloat/berkeley-softfloat-3/source/include)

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
)

add_compile_options(
    # -ffunction-sections
    # -fdata-sections
    -fno-exceptions
    -fno-rtti
)

# add_link_options(
#     -Wl,--gc-sections
# )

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

add_subdirectory(src)
