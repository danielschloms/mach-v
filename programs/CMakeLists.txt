cmake_minimum_required(VERSION 3.20)

# --- Cross compiler ---

# The compiler has to be set before project(), which checks it
set(RISCV_GCC_PREFIX "riscv32-unknown-elf-" CACHE STRING "RISC-V GCC Prefix")
set(RISCV_ARCH "rv32i" CACHE STRING "RISC-V Architecture")
set(RISCV_ABI "ilp32" CACHE STRING "RISC-V ABI")

# Bare metal: no operating system. CMake's compiler checks build a static
# library, as a program can't be linked without our runtime (crt0).
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR riscv)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_C_COMPILER ${RISCV_GCC_PREFIX}gcc)
set(CMAKE_CXX_COMPILER ${RISCV_GCC_PREFIX}g++)
set(CMAKE_ASM_COMPILER ${RISCV_GCC_PREFIX}gcc)

project(TVPrograms LANGUAGES ASM C CXX)

# A build directory keeps the compiler it was first configured with
get_filename_component(EXPECTED_COMPILER "${RISCV_GCC_PREFIX}gcc" NAME)
get_filename_component(ACTUAL_COMPILER "${CMAKE_C_COMPILER}" NAME)
if(NOT ACTUAL_COMPILER STREQUAL EXPECTED_COMPILER)
    message(FATAL_ERROR "This build directory uses ${CMAKE_C_COMPILER}, not ${RISCV_GCC_PREFIX}gcc. "
                        "Reconfigure it from scratch: cmake --fresh ...")
endif()

set(CMAKE_OBJDUMP ${RISCV_GCC_PREFIX}objdump)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-march=${RISCV_ARCH} -mabi=${RISCV_ABI})
add_link_options(-march=${RISCV_ARCH} -mabi=${RISCV_ABI})

# The simulator's devices are at 32 bit addresses sign extended to XLEN: on
# RV64, tohost is at 0xffffffff80000000 (the linker scripts default to RV32)
if(RISCV_ARCH MATCHES "^rv64")
    add_link_options(-Wl,--defsym=__tohost_address=0xffffffff80000000)
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/utility.cmake)

# Extensions of RISCV_ARCH, e.g. i;m;zicsr;zifencei;zve32x;zvl128b
riscv_arch_extensions("${RISCV_ARCH}" ARCH_EXTENSIONS)

# --- Linker scripts & simulators ---

set(CRT_DIR ${PROJECT_SOURCE_DIR}/runtime)
set(LDSCRIPT "${CRT_DIR}/link.ld")
set(LDSCRIPT_NO_GP "${CRT_DIR}/link_no_gp.ld")

# The QEMU virt machine expects a different memory layout (RAM at 0x80000000),
# so just provide a different linker script
option(QEMU "Build embench-iot for QEMU RISC-V virt machine" OFF)
if(QEMU)
    set(LDSCRIPT "${CRT_DIR}/link_qemu.ld")
endif()

# Build directory of the simulators the tests run on. Their XLEN has to match
# RISCV_ARCH: scripts/build/tvbuild.sh builds RV32 into build/, RV64 into build-rv64/.
set(SIMULATOR_BUILD_DIR "${PROJECT_SOURCE_DIR}/../build" CACHE PATH "Build directory of the simulators")
set(SIMULATOR_JIT "${SIMULATOR_BUILD_DIR}/src/mach-v")
set(SIMULATOR_INTERPRETED "${SIMULATOR_BUILD_DIR}/src/mach-v-interpreted")

# --- Helpers ---

# Link a program with the runtime (crt0, newlib) and the given linker script
function(link_bare_metal TARGET LINKER_SCRIPT)
    target_link_libraries(${TARGET} PRIVATE crt0 c semihost gcc m)
    target_link_options(${TARGET} PRIVATE -nostartfiles -T${LINKER_SCRIPT})
    # Relink when the linker script changes
    set_property(TARGET ${TARGET} APPEND PROPERTY LINK_DEPENDS ${LINKER_SCRIPT})
endfunction()

# Write the disassembly of a program to <target>_dump.txt after building it
function(add_disassembly TARGET)
    add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_OBJDUMP} -D ${TARGET} > ${TARGET}_dump.txt
    )
endfunction()

# Run a program on both simulators, as tests <name>_jit and <name>_int. The
# JIT compiles every re-entered block (-t 1) on the execution thread (-s), so
# that the tests cover compiled code deterministically. The default threshold
# would leave most blocks of a test interpreted. Further arguments are passed to
# both simulators: --stop-on-trap for programs with the runtime, whose trap
# handler skips the instruction, so a program that crashes could still pass.
function(add_simulator_tests TARGET NAME)
    add_test(NAME ${NAME}_jit COMMAND ${SIMULATOR_JIT} -s -t 1 ${ARGN} $<TARGET_FILE:${TARGET}>)
    add_test(NAME ${NAME}_int COMMAND ${SIMULATOR_INTERPRETED} ${ARGN} $<TARGET_FILE:${TARGET}>)
endfunction()

# Run a program with another optimization level of the JIT (0-3), as test
# <name>_jitO<level>. Otherwise as <name>_jit.
function(add_opt_level_test TARGET NAME LEVEL)
    add_test(NAME ${NAME}_jitO${LEVEL}
        COMMAND ${SIMULATOR_JIT} -s -t 1 -O${LEVEL} --stop-on-trap $<TARGET_FILE:${TARGET}>)
endfunction()

# Run a program with background compilation (the default of mach-v), as test
# <name>_jitbg: blocks are interpreted while another thread compiles them, and
# replaced while the program runs. A low threshold makes them hot early, but the
# program still has to run for some 100 ms, or it ends before anything is
# compiled. The test therefore also fails if no compiled block was executed.
# Only for programs that exit through semihosting.
function(add_background_test TARGET NAME)
    add_test(NAME ${NAME}_jitbg COMMAND ${SIMULATOR_JIT} -t 1000 --stop-on-trap $<TARGET_FILE:${TARGET}>)
    # Replaces the check of the exit code. A hang fails (a few seconds are normal).
    set_tests_properties(${NAME}_jitbg PROPERTIES TIMEOUT 120 PASS_REGULAR_EXPRESSION
        "ADP_Stopped_ApplicationExit, subcode 0\n.*Total compiled blocks executed: [1-9]")
endfunction()

# --- Programs and tests ---

enable_testing()

add_subdirectory(runtime)
add_subdirectory(src)
# Outside of this directory, so it needs a binary directory
add_subdirectory(${PROJECT_SOURCE_DIR}/../tests ${PROJECT_BINARY_DIR}/tests)
