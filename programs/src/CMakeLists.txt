add_executable(simple simple/simple.c)
target_link_libraries(simple PUBLIC crt0 -lc -lgcc)

add_executable(print print/print.c)
target_link_libraries(print PUBLIC c semihost crt0)

add_executable(simple_asm simple_asm/simple_asm.S)
