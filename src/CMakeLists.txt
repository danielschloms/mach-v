add_executable(toy-v main.cpp)
target_include_directories(toy-v PRIVATE ${ELFIO_DIR})

add_library(elfloader STATIC)
target_include_directories(elfloader PRIVATE ${ELFIO_DIR})

add_library(decoder STATIC)

include_directories(${INCLUDE_DIR})

add_subdirectory(elfloader)
add_subdirectory(decoder)

target_link_libraries(decoder PRIVATE gccjit)

target_link_libraries(toy-v PRIVATE
  elfloader
  decoder
)

set(PRINT_ASM Off CACHE BOOL "Print Assembly")

if(PRINT_ASM)
  target_compile_definitions(decoder PUBLIC PRINT_ASM)
endif()
