add_executable(${PROJECT_NAME} main.cpp)
add_executable(${PROJECT_NAME}-interpreted main.cpp)

add_library(elfloader STATIC)
add_library(decoder STATIC)
add_library(decoder-interpreted STATIC)
add_library(jit STATIC)
add_library(semihosting STATIC)
add_library(mmu STATIC)
# add_library(architecture INTERFACE)

# TODO: use CMake header only targets (e.g. elfio::elfio)
# target_include_directories(elfloader PRIVATE )
include_directories(
  ${PROJECT_INCLUDE}
  ${ELFIO_INCLUDE}
  ${RAYLIB_INCLUDE}
  ${SOFTFLOAT_INCLUDE}
  ${LIBGCCJIT_INCLUDE}
)

add_subdirectory(elfloader)
add_subdirectory(decoder)
add_subdirectory(jit)
add_subdirectory(semihosting)
add_subdirectory(mmu)

target_link_libraries(${PROJECT_NAME} PRIVATE
  elfloader
  decoder
  mmu
  raylib_static
)

set_target_properties(${PROJECT_NAME} PROPERTIES ENABLE_EXPORTS TRUE)

target_link_libraries(${PROJECT_NAME}-interpreted PRIVATE
  elfloader
  decoder-interpreted
  mmu
  raylib_static
)

set(PRINT_ASM Off CACHE BOOL "Print assembly")
set(PRINT_RW Off CACHE BOOL "Print register reads and writes")
set(NO_MMU Off CACHE BOOL "No virtual addressing, simple access checking")

if(PRINT_ASM)
  add_compile_definitions(PRINT_ASM)
endif()
if(PRINT_RW)
  add_compile_definitions(PRINT_RW)
endif()
if(NO_MMU)
  add_compile_definitions(NO_MMU)
endif()

target_compile_definitions(${PROJECT_NAME}-interpreted PUBLIC INTERPRETED)
target_compile_definitions(decoder-interpreted PUBLIC INTERPRETED)
