set(EMBENCH_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/embench-iot/src)
set(EMBENCH_SUPPORT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/embench-iot/support)

# Repetitions of each benchmark's work: longer runs for benchmarking the
# simulator (scripts/regression/ab-bench.py builds them into separate directories)
set(EMBENCH_SCALE 1 CACHE STRING "embench-iot GLOBAL_SCALE_FACTOR")

# One program per benchmark directory
list_subdirs(BENCHMARKS ${EMBENCH_SRC_DIR})

foreach(BENCHMARK ${BENCHMARKS})
    file(GLOB BENCHMARK_SOURCES CONFIGURE_DEPENDS ${EMBENCH_SRC_DIR}/${BENCHMARK}/*.c)
    add_executable(${BENCHMARK}
        ${EMBENCH_SUPPORT_DIR}/main.c
        ${EMBENCH_SUPPORT_DIR}/beebsc.c
        boardsupport.c
        ${BENCHMARK_SOURCES}
    )
    target_include_directories(${BENCHMARK} PRIVATE ${EMBENCH_SUPPORT_DIR})
    target_compile_definitions(${BENCHMARK} PRIVATE
        WARMUP_HEAT=0
        GLOBAL_SCALE_FACTOR=${EMBENCH_SCALE}
    )
    link_bare_metal(${BENCHMARK} ${LDSCRIPT})
    add_disassembly(${BENCHMARK})

    # The QEMU builds can't run on the simulator
    if(NOT QEMU)
        add_simulator_tests(${BENCHMARK} ${BENCHMARK}_embench)
    endif()
endforeach()

# wikisort uses a 'bool' typedef, which is a reserved keyword from C23 on
set_target_properties(wikisort PROPERTIES C_STANDARD 17)
