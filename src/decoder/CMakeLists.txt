target_sources(decoder PRIVATE decoder.cpp instructions.cpp)

# execute_process(
#     COMMAND ${CMAKE_CXX_COMPILER} -print-file-name=include
#     OUTPUT_VARIABLE GCC_INCLUDE_DIR
#     OUTPUT_STRIP_TRAILING_WHITESPACE
# )
# target_include_directories(decoder PRIVATE ${GCC_INCLUDE_DIR})
target_link_libraries(decoder PRIVATE gccjit)
