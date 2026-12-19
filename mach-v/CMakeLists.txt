# --- Third party ---

add_subdirectory(thirdparty)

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
