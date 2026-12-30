# Translation of RISC-V instructions, only for the JIT simulator
add_library(translator STATIC
    arithmetic.cpp
    atomics.cpp
    block_translator.cpp
    csr.cpp
    floating_point.cpp
    jumps.cpp
    loads_stores.cpp
    registers.cpp
)
target_link_libraries(translator PUBLIC jit PRIVATE gccjit)
