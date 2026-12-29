# Translation of RISC-V instructions, only for the JIT simulator
add_library(translator STATIC block_translator.cpp)
target_link_libraries(translator PUBLIC jit PRIVATE gccjit)
