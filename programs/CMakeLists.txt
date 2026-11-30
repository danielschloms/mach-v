cmake_minimum_required(VERSION 3.16)

project(TVPrograms
    LANGUAGES ASM C CXX
)

enable_testing()

include(../cmake/utility.cmake)

set(RISCV_GCC_PREFIX "riscv32-unknown-elf-" CACHE STRING "RISC-V GCC Prefix")
set(RISCV_ARCH "rv32i" CACHE STRING "RISC-V Architecture")
set(RISCV_ABI "ilp32" CACHE STRING "RISC-V ABI")

set(CMAKE_EXPORT_COMPILE_COMMANDS On)
set(CMAKE_C_COMPILER ${RISCV_GCC_PREFIX}gcc)
set(CMAKE_CXX_COMPILER ${RISCV_GCC_PREFIX}g++)
set(CMAKE_ASM_COMPILER ${RISCV_GCC_PREFIX}gcc)
set(CMAKE_OBJDUMP ${RISCV_GCC_PREFIX}objdump)

set(CRT_DIR ${PROJECT_SOURCE_DIR}/runtime)

set(ARCH_ABI_FLAGS "-march=${RISCV_ARCH} -mabi=${RISCV_ABI}")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${ARCH_ABI_FLAGS}")
set(CMAKE_CXX_FLAGS "${CMAKE_C_FLAGS} ${ARCH_ABI_FLAGS}")
set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} ${ARCH_ABI_FLAGS}")

set(LDSCRIPT "${CRT_DIR}/link.ld")
set(LDSCRIPT_NO_GP "${CRT_DIR}/link_no_gp.ld")
set(SIMULATOR_JIT "${CMAKE_CURRENT_SOURCE_DIR}/../build/src/mach-v")
set(SIMULATOR_INTERPRETED "${CMAKE_CURRENT_SOURCE_DIR}/../build/src/mach-v-interpreted")

# The QEMU virt machine expects a different memory layout (RAM at 0x80000000),
# so just provide a different linker script
option(QEMU "Build embench-iot for QEMU RISC-V virt machine" OFF)
if(QEMU)
    set(LDSCRIPT "${CRT_DIR}/link_qemu.ld")
endif()

# Get extensions
set(ARCH_EXTENSIONS "")
riscv_arch_extensions("${RISCV_ARCH}" ARCH_EXTENSIONS)

add_subdirectory(runtime)
add_subdirectory(src)
