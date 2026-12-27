add_library(semihosting STATIC semihosting.cpp)
target_link_libraries(semihosting PUBLIC machine)
