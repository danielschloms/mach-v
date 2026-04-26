# cmake_minimum_required(VERSION 3.16)

# project(TVPrograms
#     LANGUAGES ASM C CXX
# )

# set(CMAKE_EXPORT_COMPILE_COMMANDS On)
# set(CMAKE_C_COMPILER riscv32-unknown-elf-gcc)
# set(CMAKE_CXX_COMPILER riscv32-unknown-elf-g++)
# set(CMAKE_ASM_COMPILER riscv32-unknown-elf-gcc)

# set(CRT_DIR ${PROJECT_SOURCE_DIR}/runtime)
# set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -march=rv32imafdc_zicsr_zifencei_zaamo_zalrsc_zve32f_zve32x_zve64d_zve64f_zve64x_zvl128b_zvl32b_zvl64b -mabi=ilp32d -ffreestanding -nostdlib -nostartfiles")
# set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} -march=rv32imafdc_zicsr_zifencei_zaamo_zalrsc_zve32f_zve32x_zve64d_zve64f_zve64x_zvl128b_zvl32b_zvl64b -mabi=ilp32d -ffreestanding -nostdlib -nostartfiles")
# set(LDSCRIPT "${PROJECT_SOURCE_DIR}/runtime/link.ld")
# set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -nostdlib -Wl,-m,elf32lriscv,--oformat=elf32-littleriscv -T ${LDSCRIPT}")
# # set(CRT_DIR ${CMAKE})
# add_subdirectory(src)

cmake_minimum_required(VERSION 3.16)

project(TVPrograms
    LANGUAGES ASM C CXX
)

set(RISCV_GCC_PREFIX "riscv32-unknown-elf" CACHE STRING "RISC-V GCC Prefix")
set(RISCV_ARCH "rv32imfac" CACHE STRING "RISC-V Architecture")
set(RISCV_ABI "ilp32f" CACHE STRING "RISC-V ABI")

set(CMAKE_EXPORT_COMPILE_COMMANDS On)
set(CMAKE_C_COMPILER ${RISCV_GCC_PREFIX}-gcc)
set(CMAKE_CXX_COMPILER ${RISCV_GCC_PREFIX}-g++)
set(CMAKE_ASM_COMPILER ${RISCV_GCC_PREFIX}-gcc)

set(CRT_DIR ${PROJECT_SOURCE_DIR}/runtime)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -ffreestanding -nostdlib -nostartfiles -march=${RISCV_ARCH} -mabi=${RISCV_ABI}")
set(CMAKE_CXX_FLAGS "${CMAKE_C_FLAGS} -ffreestanding -nostdlib -nostartfiles -march=${RISCV_ARCH} -mabi=${RISCV_ABI}")
set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} -ffreestanding -nostdlib -nostartfiles -march=${RISCV_ARCH} -mabi=${RISCV_ABI}")
set(LDSCRIPT "${PROJECT_SOURCE_DIR}/runtime/link.ld")
# set(CRT_DIR ${CMAKE})
add_subdirectory(src)
