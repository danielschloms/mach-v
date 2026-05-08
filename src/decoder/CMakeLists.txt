target_sources(decoder PRIVATE decoder.cpp instructions.cpp)

target_link_libraries(decoder PRIVATE gccjit)
