target_sources(jit PRIVATE
    gccjit/gccjit.cpp
    gccjit/translations.cpp
    gccjit/parent.cpp
    gccjit/helpers.cpp
)

target_link_libraries(jit PRIVATE gccjit mmu)

find_package(Threads REQUIRED)
target_link_libraries(jit PUBLIC Threads::Threads)
