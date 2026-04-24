cmake_minimum_required(VERSION 3.16)
project(
    toy-v
    LANGUAGES CXX
)

set(CMAKE_EXPORT_COMPILE_COMMANDS On)
set(CMAKE_CXX_COMPILER g++-14)
set(CMAKE_CXX_STANDARD 23)

add_subdirectory(thirdparty)

set(INCLUDE_DIR ${PROJECT_SOURCE_DIR}/include)
set(THIRDPARTY_DIR ${PROJECT_SOURCE_DIR}/thirdparty)
set(ELFIO_DIR ${THIRDPARTY_DIR}/ELFIO)

add_compile_options(-Ofast)

add_subdirectory(src)
