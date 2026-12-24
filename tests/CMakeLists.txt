# Tests of the simulator. Part of the guest project (programs/CMakeLists.txt),
# which sets up the cross compiler, linker scripts, simulators and helpers.

add_subdirectory(regression)
add_subdirectory(riscv-tests)
# Runs on the host. Built with the simulators (mach-v/src/CMakeLists.txt).
add_test(NAME host_float COMMAND ${SIMULATOR_BUILD_DIR}/src/host-float-test)
# Slow to generate and build (~3900 tests, needs go and spike), so off by
# default (scripts/build/pbuild.sh --vector-tests)
option(VECTOR_TESTS "Build the riscv-vector-tests" OFF)
if(VECTOR_TESTS)
    add_subdirectory(riscv-vector-tests)
else()
    message(STATUS "riscv-vector-tests: skipping (VECTOR_TESTS=OFF)")
endif()
# Needs uv and Sail (tests/arch-test/get-sail.sh), so off by default
# (scripts/build/pbuild.sh --arch-tests)
option(ARCH_TESTS "Build the RISC-V architecture tests (riscv-arch-test)" OFF)
if(ARCH_TESTS)
    add_subdirectory(arch-test)
else()
    message(STATUS "riscv-arch-test: skipping (ARCH_TESTS=OFF)")
endif()
