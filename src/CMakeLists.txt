add_executable(toy-v main.cpp)
target_include_directories(toy-v PRIVATE ${ELFIO_DIR})

add_library(elfloader STATIC)
target_include_directories(elfloader PRIVATE ${ELFIO_DIR})

include_directories(${INCLUDE_DIR})

add_subdirectory(elfloader)

target_link_libraries(toy-v elfloader)
