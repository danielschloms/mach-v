add_executable(toy-v main.cpp)

add_library(elfloader STATIC)
target_include_directories(elfloader PRIVATE ${ELFIO_DIR})

add_library(decoder STATIC)
add_library(jit STATIC)

include_directories(${INCLUDE_DIR})

add_subdirectory(elfloader)
add_subdirectory(decoder)
add_subdirectory(jit)

target_link_libraries(decoder PRIVATE jit)

target_link_libraries(toy-v PRIVATE
  elfloader
  decoder
)

set(PRINT_ASM Off CACHE BOOL "Print assembly")
set(INTERPRETED Off CACHE BOOL "Interpreted execution only")
set(NO_BT_MAP Off CACHE BOOL "Don't use branch target map")

if(PRINT_ASM)
  target_compile_definitions(decoder PUBLIC PRINT_ASM)
  target_compile_definitions(jit PUBLIC PRINT_ASM)
endif()

if(INTERPRETED)
  target_compile_definitions(toy-v PUBLIC INTERPRETED)
  target_compile_definitions(decoder PUBLIC INTERPRETED)
endif()

if(NO_BT_MAP)
  target_compile_definitions(toy-v PUBLIC NO_BT_MAP)
endif()

if(NATIVE)
  target_compile_definitions(toy-v PUBLIC NATIVE)
endif()