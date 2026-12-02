set(SOFTFLOAT_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/berkeley-softfloat-3/source)
set(SOFTFLOAT_PATCHES_DIR ${CMAKE_CURRENT_SOURCE_DIR}/patches)

# The source lists of the FAST_INT64 configuration (the only one used)
include(FAST_INT64.cmake)

list(TRANSFORM PRIMITIVES_SOURCES PREPEND ${SOFTFLOAT_SRC_DIR}/)
list(TRANSFORM SPECIALIZE_SOURCES PREPEND ${SOFTFLOAT_SRC_DIR}/RISCV/)
list(TRANSFORM OTHERS_SOURCES PREPEND ${SOFTFLOAT_SRC_DIR}/)
list(TRANSFORM PATCHES_SOURCES PREPEND ${SOFTFLOAT_PATCHES_DIR}/)

add_library(softfloat STATIC
  ${PRIMITIVES_SOURCES}
  ${SPECIALIZE_SOURCES}
  ${OTHERS_SOURCES}
  ${PATCHES_SOURCES}
)

# The specialization (specialize.h) and platform (platform.h) are public, as
# softvector uses softfloat internals (internals.h)
target_include_directories(softfloat
  PUBLIC ${SOFTFLOAT_SRC_DIR}/RISCV
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  PUBLIC ${SOFTFLOAT_PATCHES_DIR}
  PUBLIC ${SOFTFLOAT_SRC_DIR}/include
)

# Public, as the configuration has to match for users of softfloat internals,
# e.g. INLINE_LEVEL decides which primitives are inline functions in headers
target_compile_definitions(softfloat PUBLIC
  SOFTFLOAT_ROUND_ODD
  INLINE_LEVEL=5
  SOFTFLOAT_FAST_DIV32TO16
  SOFTFLOAT_FAST_DIV64TO32
  SOFTFLOAT_FAST_INT64
)
