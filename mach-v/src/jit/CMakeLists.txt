find_package(Threads REQUIRED)

add_library(jit STATIC
    gccjit/gccjit.cpp
    gccjit/translations.cpp
    gccjit/memory_access.cpp
    gccjit/parent.cpp
    gccjit/helpers.cpp
    gccjit/print_rw.cpp
    gccjit/batch.cpp
    gccjit/state_cache.cpp
)
target_link_libraries(jit PRIVATE gccjit mmu)
# Background compilation
target_link_libraries(jit PUBLIC Threads::Threads)
