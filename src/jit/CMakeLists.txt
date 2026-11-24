target_sources(jit PRIVATE
    gccjit/gccjit.cpp
    gccjit/translations.cpp
    gccjit/parent.cpp
)

target_link_libraries(jit PRIVATE gccjit mmu)
