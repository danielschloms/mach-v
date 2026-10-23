set(SOFTFLOAT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/berkeley-softfloat-3)
file(GLOB SOFTFLOAT_SOURCES ${SOFTFLOAT_DIR}/*.c)
add_library(softfloat STATIC)