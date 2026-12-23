# Tests of the simulator. Part of the guest project (programs/CMakeLists.txt),
# which sets up the cross compiler, linker scripts, simulators and helpers.

add_subdirectory(regression)
add_subdirectory(riscv-tests)
# Slow to generate and build (~3900 tests, needs go and spike), so off by
# default (scripts/build/pbuild.sh --vector-tests)
option(VECTOR_TESTS "Build the riscv-vector-tests" OFF)
if(VECTOR_TESTS)
    add_subdirectory(riscv-vector-tests)
else()
    message(STATUS "riscv-vector-tests: skipping (VECTOR_TESTS=OFF)")
endif()
