add_executable(toy-v main.cpp)
target_include_directories(toy-v PRIVATE ${ELFIO_DIR})

add_library(elfreader STATIC)

include_directories(${INCLUDE_DIR})

add_subdirectory(elfreader)

target_link_libraries(toy-v elfreader)