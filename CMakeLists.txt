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

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic -Wswitch-default")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -Ofast -march=native -mtune=native")

add_subdirectory(src)
