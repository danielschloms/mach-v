add_executable(toy-v main.cpp)
add_executable(toy-v-interpreted main.cpp)

add_library(elfloader STATIC)
add_library(decoder STATIC)
add_library(decoder-interpreted STATIC)
add_library(jit STATIC)
add_library(semihosting STATIC)
add_library(mmu STATIC)

# TODO: use CMake header only targets (e.g. elfio::elfio)
# target_include_directories(elfloader PRIVATE )
include_directories(${INCLUDE_DIR} ${ELFIO_DIR} ${RAYLIB_INCLUDE})

add_subdirectory(elfloader)
add_subdirectory(decoder)
add_subdirectory(jit)
add_subdirectory(semihosting)
add_subdirectory(mmu)

target_link_libraries(jit PRIVATE gccjit mmu)
target_link_libraries(decoder PRIVATE jit semihosting mmu)
target_link_libraries(decoder-interpreted PRIVATE jit semihosting mmu)

target_link_libraries(toy-v PRIVATE
  elfloader
  decoder
  mmu
  raylib_static
)

set_target_properties(toy-v PROPERTIES ENABLE_EXPORTS TRUE)

target_link_libraries(toy-v-interpreted PRIVATE
  elfloader
  decoder-interpreted
  mmu
  raylib_static
)

set(PRINT_ASM Off CACHE BOOL "Print assembly")
set(PRINT_RW Off CACHE BOOL "Print register reads and writes")

if(PRINT_ASM)
  add_compile_definitions(PRINT_ASM)
endif()
if(PRINT_RW)
  add_compile_definitions(PRINT_RW)
endif()

target_compile_definitions(toy-v-interpreted PUBLIC INTERPRETED)
target_compile_definitions(decoder-interpreted PUBLIC INTERPRETED)
