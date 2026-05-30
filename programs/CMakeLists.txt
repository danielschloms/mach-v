cmake_minimum_required(VERSION 3.16)

project(TVPrograms
    LANGUAGES ASM C CXX
)

set(RISCV_GCC_PREFIX "riscv32-unknown-elf-" CACHE STRING "RISC-V GCC Prefix")
set(RISCV_ARCH "rv32i" CACHE STRING "RISC-V Architecture")
set(RISCV_ABI "ilp32" CACHE STRING "RISC-V ABI")

set(CMAKE_EXPORT_COMPILE_COMMANDS On)
set(CMAKE_C_COMPILER ${RISCV_GCC_PREFIX}gcc)
set(CMAKE_CXX_COMPILER ${RISCV_GCC_PREFIX}g++)
set(CMAKE_ASM_COMPILER ${RISCV_GCC_PREFIX}gcc)

set(CRT_DIR ${PROJECT_SOURCE_DIR}/runtime)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -ffreestanding -march=${RISCV_ARCH} -mabi=${RISCV_ABI}")
set(CMAKE_CXX_FLAGS "${CMAKE_C_FLAGS} -ffreestanding -march=${RISCV_ARCH} -mabi=${RISCV_ABI}")
set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} -ffreestanding -march=${RISCV_ARCH} -mabi=${RISCV_ABI}")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -nostdlib")
set(LDSCRIPT "${PROJECT_SOURCE_DIR}/runtime/bm_link.ld")

add_subdirectory(runtime)
add_subdirectory(src)
