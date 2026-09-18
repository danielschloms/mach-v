add_executable(print print/print.c)
target_link_libraries(print PRIVATE crt0 c semihost gcc)
target_link_options(print PRIVATE
    "-nostartfiles"
    "-Wl,--wrap=_exit"
)

add_executable(simple simple/simple.c)
target_link_libraries(simple PRIVATE crt0 c semihost gcc)
target_link_options(simple PRIVATE
    "-nostartfiles"
    "-Wl,--wrap=_exit"
)

add_executable(simple_asm simple_asm/simple_asm.S)
target_link_libraries(simple_asm PRIVATE crt0)
target_link_options(simple_asm PRIVATE
    "-nostartfiles"
    "-Wl,--wrap=_exit"
)
