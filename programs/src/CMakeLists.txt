add_executable(simple simple/simple.c)
target_link_libraries(simple PUBLIC crt0)
add_executable(simple_asm simple_asm/simple_asm.S)

target_link_options(simple PRIVATE "-T${LDSCRIPT}")
target_link_options(simple_asm PRIVATE "-T${LDSCRIPT}")
