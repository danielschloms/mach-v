# Ignore third party library warnings
add_compile_options(-w)

add_subdirectory(ELFIO)
if(VIDEO)
  add_subdirectory(raylib)
endif()
add_subdirectory(softfloat)

# --- softvector ---

# softvector executes the RISC-V V extension. It is built static, against the
# softfloat above, so that there is only one softfloat (and one set of
# exception flags / rounding mode). MACHV_SOFTVECTOR_DIR can point to a
# different softvector checkout. The bundled default is not stored in the
# cache, so that build directories survive a move of the source tree.
set(MACHV_SOFTVECTOR_DIR "" CACHE PATH
    "softvector source directory (empty: the bundled submodule)")
if(MACHV_SOFTVECTOR_DIR)
  set(SOFTVECTOR_DIR ${MACHV_SOFTVECTOR_DIR})
else()
  set(SOFTVECTOR_DIR ${CMAKE_CURRENT_SOURCE_DIR}/softvector)
endif()

if(NOT EXISTS ${SOFTVECTOR_DIR}/CMakeLists.txt)
  message(FATAL_ERROR "softvector directory (${SOFTVECTOR_DIR}) is not a softvector source directory, see MACHV_SOFTVECTOR_DIR")
endif()
set(SOFTVECTOR_SHARED OFF CACHE BOOL "" FORCE)
set(SOFTVECTOR_BUNDLED_SOFTFLOAT OFF CACHE BOOL "" FORCE)
set(SOFTVECTOR_SOFTFLOAT_TARGET softfloat CACHE STRING "" FORCE)
set(SOFTVECTOR_SOFTFLOAT_EXT_HEADER softfloat_spike.h CACHE STRING "" FORCE)
set(SOFTVECTOR_BUILD_DOC OFF CACHE BOOL "" FORCE)
add_subdirectory(${SOFTVECTOR_DIR} softvector)

# --- Link time ---

# The two biggest libraries are compiled to machine code up front instead of
# going through LTO with the simulator: LTO of softvector and raylib made
# every link of mach-v take about 30 s. Their functions do enough work per call
# that inlining them does not matter. softfloat stays in LTO, so that F
# instruction handlers inline its entry points.
set(NO_LTO_TARGETS softvector)
if(VIDEO)
  list(APPEND NO_LTO_TARGETS raylib)
endif()
foreach(target IN LISTS NO_LTO_TARGETS)
  target_compile_options(${target} PRIVATE -fno-lto)
endforeach()
