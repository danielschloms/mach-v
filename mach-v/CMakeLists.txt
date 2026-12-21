# --- Third party ---

# Static analysis (ENABLE_CLANG_TIDY, ENABLE_CPPCHECK) only checks the simulator
set(MACHV_CXX_CLANG_TIDY ${CMAKE_CXX_CLANG_TIDY})
set(MACHV_CXX_CPPCHECK ${CMAKE_CXX_CPPCHECK})
unset(CMAKE_CXX_CLANG_TIDY)
unset(CMAKE_CXX_CPPCHECK)
add_subdirectory(thirdparty)
set(CMAKE_CXX_CLANG_TIDY ${MACHV_CXX_CLANG_TIDY})
set(CMAKE_CXX_CPPCHECK ${MACHV_CXX_CPPCHECK})

# --- Simulator ---

# Only for the simulator itself, not for the third party libraries above
add_compile_definitions(MACHV_XLEN=${XLEN} MACHV_VLEN=${VLEN})
if(PRINT_ASM)
    add_compile_definitions(PRINT_ASM)
endif()
if(PRINT_RW)
    add_compile_definitions(PRINT_RW)
endif()
if(NO_MMU)
    add_compile_definitions(NO_MMU)
endif()
if(VIDEO)
    add_compile_definitions(MACHV_VIDEO)
endif()
add_compile_definitions(MACHV_ROM_BASE=${MEMORY_ROM_BASE} MACHV_RAM_BASE=${MEMORY_RAM_BASE})

# Headers used by (almost) all parts of the simulator: its own headers and the
# third party headers they include (ELFIO, softfloat types, libgccjit)
find_path(LIBGCCJIT_INCLUDE libgccjit.h
  PATHS /usr/lib/gcc/x86_64-linux-gnu/*/include
)
include_directories(
  include
  thirdparty/ELFIO
  thirdparty/softfloat/berkeley-softfloat-3/source/include
  ${LIBGCCJIT_INCLUDE}
)

add_subdirectory(src)
