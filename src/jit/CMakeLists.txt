target_sources(jit PRIVATE instructions.cpp)

target_link_libraries(jit PRIVATE gccjit)
