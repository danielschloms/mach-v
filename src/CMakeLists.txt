add_executable(toy-v main.cpp)
add_executable(toy-v-interpreted main.cpp)

add_library(elfloader STATIC)
target_include_directories(elfloader PRIVATE ${ELFIO_DIR})

add_library(decoder STATIC)
add_library(decoder-interpreted STATIC)
add_library(jit STATIC)

include_directories(${INCLUDE_DIR})

add_subdirectory(elfloader)
add_subdirectory(decoder)
add_subdirectory(jit)

target_link_libraries(decoder PRIVATE jit)
target_link_libraries(decoder-interpreted PRIVATE jit)

target_link_libraries(toy-v PRIVATE
  elfloader
  decoder
)

target_link_libraries(toy-v-interpreted PRIVATE
  elfloader
  decoder-interpreted
)

set(PRINT_ASM Off CACHE BOOL "Print assembly")

if(PRINT_ASM)
  target_compile_definitions(decoder PUBLIC PRINT_ASM)
  target_compile_definitions(decoder-interpreted PUBLIC PRINT_ASM)
  target_compile_definitions(jit PUBLIC PRINT_ASM)
endif()

target_compile_definitions(toy-v-interpreted PUBLIC INTERPRETED)
target_compile_definitions(decoder-interpreted PUBLIC INTERPRETED)

if(NATIVE)
  target_compile_definitions(toy-v PUBLIC NATIVE)
endif()
