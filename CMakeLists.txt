cmake_minimum_required(VERSION 3.16)
project(
    toy-v
    LANGUAGES CXX
)

include(cmake/utility.cmake)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
set(CMAKE_EXPORT_COMPILE_COMMANDS On)
set(CMAKE_CXX_STANDARD 23)

add_subdirectory(thirdparty)

set(INCLUDE_DIR ${PROJECT_SOURCE_DIR}/include)
set(THIRDPARTY_DIR ${PROJECT_SOURCE_DIR}/thirdparty)
set(ELFIO_DIR ${THIRDPARTY_DIR}/ELFIO)
set(RAYLIB_INCLUDE ${THIRDPARTY_DIR}/raylib/src)

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    add_compile_options(
        -Ofast
        -march=native
        -mtune=native
    )
endif()

add_compile_options(
    -Wall
    -Wextra
    -Wpedantic
    -Wswitch-default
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

add_subdirectory(src)
