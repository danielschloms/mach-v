cmake_minimum_required(VERSION 3.16)

project(TVPrograms
    LANGUAGES ASM C CXX
)

set(CMAKE_EXPORT_COMPILE_COMMANDS On)
set(CMAKE_C_COMPILER riscv64-unknown-elf-gcc)
set(CMAKE_CXX_COMPILER riscv64-unknown-elf-g++)
set(CMAKE_ASM_COMPILER riscv64-unknown-elf-gcc)

set(CRT_DIR ${PROJECT_SOURCE_DIR}/runtime)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -ffreestanding -nostartfiles")
set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} -ffreestanding -nostartfiles")
set(LDSCRIPT "${PROJECT_SOURCE_DIR}/runtime/link.ld")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -T ${LDSCRIPT}")
# set(CRT_DIR ${CMAKE})
add_subdirectory(src)
