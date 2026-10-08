macro(add_periphery_test NAME SOURCE)
    add_executable(${NAME} ${SOURCE})
    target_link_libraries(${NAME} PRIVATE crt0 c semihost gcc)
    target_link_options(${NAME} PRIVATE
        "-nostartfiles"
        # "-Wl,--wrap=_exit"
        "-T${LDSCRIPT}"
    )
    # TODO: add post-build objdump here
endmacro()

add_periphery_test(video video.c)
