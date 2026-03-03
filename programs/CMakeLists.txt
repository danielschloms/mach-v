cmake_minimum_required(VERSION 3.16)

project(TVPrograms
    LANGUAGES ASM C CXX
)

set(CMAKE_EXPORT_COMPILE_COMMANDS On)
set(CMAKE_C_COMPILER riscv64-unknown-elf-gcc)
set(CMAKE_CXX_COMPILER riscv64-unknown-elf-g++)
set(CMAKE_ASM_COMPILER riscv64-unknown-elf-gcc)


# set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -march=rv64imd -mabi=lp64d")

add_subdirectory(src)
