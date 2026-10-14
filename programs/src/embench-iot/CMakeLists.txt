set(EMBENCH_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/embench-iot/src)
set(EMBENCH_SUPPORT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/embench-iot/support)

list_subdirs(SUBDIRS ${EMBENCH_SRC_DIR})

foreach(BENCHMARK ${SUBDIRS})

    set(BENCHMARK_DIR ${EMBENCH_SRC_DIR}/${BENCHMARK})
    file(GLOB C_SOURCES CONFIGURE_DEPENDS ${BENCHMARK_DIR}/*.c)
    add_executable(${BENCHMARK}
        ${EMBENCH_SUPPORT_DIR}/main.c
        ${EMBENCH_SUPPORT_DIR}/beebsc.c
        ${CMAKE_CURRENT_SOURCE_DIR}/boardsupport.c
        ${C_SOURCES}
    )
    target_include_directories(${BENCHMARK} PRIVATE ${EMBENCH_SUPPORT_DIR})
    target_compile_definitions(${BENCHMARK} PRIVATE
        WARMUP_HEAT=0
        GLOBAL_SCALE_FACTOR=1
    )
    target_link_libraries(${BENCHMARK} PRIVATE crt0 c semihost gcc m)
    target_link_options(${BENCHMARK} PRIVATE
        "-nostartfiles"
        # "-Wl,--wrap=_exit"
        "-T${LDSCRIPT}"
    )

    add_custom_command(TARGET ${BENCHMARK}
        POST_BUILD
        COMMAND ${CMAKE_OBJDUMP} -D ${BENCHMARK} > ${BENCHMARK}_dump.txt
    )

    if(${BENCHMARK} STREQUAL "wikisort")
        # wikisort benchmark uses 'bool' typedef, which is a reserved keyword from C23 on.
        # Force C17 for wikisort.
        set_property(TARGET ${BENCHMARK} PROPERTY C_STANDARD 17)
    endif()

    # Don't register QEMU targets as tests
    if(NOT QEMU)
        add_test(NAME ${BENCHMARK}_embench_jit
            COMMAND
            ${SIMULATOR_JIT}
            ${CMAKE_CURRENT_BINARY_DIR}/${BENCHMARK}
            WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        )

        add_test(NAME ${BENCHMARK}_embench_int
            COMMAND
            ${SIMULATOR_INTERPRETED}
            ${CMAKE_CURRENT_BINARY_DIR}/${BENCHMARK}
            WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        )
    endif()

endforeach()
