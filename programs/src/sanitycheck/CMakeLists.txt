macro(add_sanitycheck NAME SOURCE)
    add_executable(${NAME} ${SOURCE})
    target_link_libraries(${NAME} PRIVATE crt0 c semihost gcc)
    target_link_options(${NAME} PRIVATE
        "-nostartfiles"
        # "-Wl,--wrap=_exit"
        "-T${LDSCRIPT}"
    )
    # TODO: add post-build objdump here
endmacro()

add_sanitycheck(print print.c)
add_sanitycheck(loops loops.c)
add_sanitycheck(csr csr.S)
