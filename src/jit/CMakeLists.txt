target_sources(jit PRIVATE
    jit.cpp
    jit_im.cpp
    jit_zicsr.cpp
)

target_link_libraries(jit PRIVATE gccjit mmu)
