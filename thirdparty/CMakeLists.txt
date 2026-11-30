# Ignore third party library warnings
add_compile_options(-w)

add_subdirectory(ELFIO)
add_subdirectory(raylib)
add_subdirectory(softfloat)

# --- softvector ---

# softvector is built static, against the softfloat above, so that there is
# only one softfloat (and one set of exception flags / rounding mode).
# MACHV_SOFTVECTOR_DIR can point to a different softvector checkout.
option(MACHV_SOFTVECTOR "Build softvector (RISC-V V extension)" OFF)
set(MACHV_SOFTVECTOR_DIR ${CMAKE_CURRENT_SOURCE_DIR}/softvector
    CACHE PATH "softvector source directory")

if(MACHV_SOFTVECTOR)
  if(NOT EXISTS ${MACHV_SOFTVECTOR_DIR}/CMakeLists.txt)
    message(FATAL_ERROR "MACHV_SOFTVECTOR_DIR (${MACHV_SOFTVECTOR_DIR}) is not a softvector source directory")
  endif()
  set(SOFTVECTOR_SHARED OFF CACHE BOOL "" FORCE)
  set(SOFTVECTOR_BUNDLED_SOFTFLOAT OFF CACHE BOOL "" FORCE)
  set(SOFTVECTOR_SOFTFLOAT_TARGET softfloat CACHE STRING "" FORCE)
  set(SOFTVECTOR_SOFTFLOAT_EXT_HEADER softfloat_spike.h CACHE STRING "" FORCE)
  set(SOFTVECTOR_BUILD_DOC OFF CACHE BOOL "" FORCE)
  add_subdirectory(${MACHV_SOFTVECTOR_DIR} softvector)
endif()
