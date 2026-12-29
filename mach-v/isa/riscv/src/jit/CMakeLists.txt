# Translation of RISC-V instructions, only for the JIT simulator
add_library(translator STATIC
    arithmetic.cpp
    block_translator.cpp
    jumps.cpp
    loads_stores.cpp
)
target_link_libraries(translator PUBLIC jit PRIVATE gccjit)
