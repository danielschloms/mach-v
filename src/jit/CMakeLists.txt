target_sources(jit PRIVATE
    jit_helpers.cpp
    jit_i.cpp
    jit_zicsr.cpp
)

target_link_libraries(jit PRIVATE gccjit)
