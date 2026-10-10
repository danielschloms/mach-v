macro(add_periphery_test NAME SOURCE)
    add_executable(${NAME} ${SOURCE})
    target_link_libraries(${NAME} PRIVATE crt0 c semihost gcc)
    target_link_options(${NAME} PRIVATE
        "-nostartfiles"
        # "-Wl,--wrap=_exit"
        "-T${LDSCRIPT}"
    )

    add_custom_command(TARGET ${NAME}
        POST_BUILD
        COMMAND ${CMAKE_OBJDUMP} -D ${NAME} > ${NAME}_dump.txt
    )

endmacro()

add_periphery_test(video video.c)
add_periphery_test(mtimer mtimer.c)
