set(EMBENCH_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/embench-iot/src)
set(EMBENCH_SUPPORT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/embench-iot/support)

# Repetitions of each benchmark's work: longer runs for benchmarking the
# simulator (scripts/bench/ab-bench.py builds them into separate directories)
set(EMBENCH_SCALE 1 CACHE STRING "embench-iot GLOBAL_SCALE_FACTOR")

# Repetitions for the tests with background compilation (add_background_test)
set(BACKGROUND_SCALE 200)
# The main loop of nsichneu is a single huge block: compiling it takes longer
# than the program runs
set(BACKGROUND_EXCLUDED nsichneu)
# Tested with -O0 and -O3 too: integer, sorting (many blocks), FP
set(OPT_LEVEL_BENCHMARKS crc32 wikisort xgboost)

# Adds benchmark BENCHMARK as program TARGET, which repeats its work SCALE times
function(add_benchmark TARGET BENCHMARK SCALE)
    file(GLOB BENCHMARK_SOURCES CONFIGURE_DEPENDS ${EMBENCH_SRC_DIR}/${BENCHMARK}/*.c)
    add_executable(${TARGET}
        ${EMBENCH_SUPPORT_DIR}/main.c
        ${EMBENCH_SUPPORT_DIR}/beebsc.c
        boardsupport.c
        ${BENCHMARK_SOURCES}
    )
    target_include_directories(${TARGET} PRIVATE ${EMBENCH_SUPPORT_DIR})
    target_compile_definitions(${TARGET} PRIVATE
        WARMUP_HEAT=0
        GLOBAL_SCALE_FACTOR=${SCALE}
    )
    link_bare_metal(${TARGET} ${LDSCRIPT})
    # wikisort uses a 'bool' typedef, which is a reserved keyword from C23 on
    if(BENCHMARK STREQUAL "wikisort")
        set_target_properties(${TARGET} PROPERTIES C_STANDARD 17)
    endif()
endfunction()

# One program per benchmark directory
list_subdirs(BENCHMARKS ${EMBENCH_SRC_DIR})

foreach(BENCHMARK ${BENCHMARKS})
    add_benchmark(${BENCHMARK} ${BENCHMARK} ${EMBENCH_SCALE})
    add_disassembly(${BENCHMARK})

    # The QEMU builds can't run on the simulator
    if(QEMU)
        continue()
    endif()
    add_simulator_tests(${BENCHMARK} ${BENCHMARK}_embench --stop-on-trap)
    if(BENCHMARK IN_LIST OPT_LEVEL_BENCHMARKS)
        add_opt_level_test(${BENCHMARK} ${BENCHMARK}_embench 0)
        add_opt_level_test(${BENCHMARK} ${BENCHMARK}_embench 3)
    endif()
    # Not in the builds for benchmarking, which only need the programs
    if(EMBENCH_SCALE EQUAL 1 AND NOT BENCHMARK IN_LIST BACKGROUND_EXCLUDED)
        add_benchmark(${BENCHMARK}_long ${BENCHMARK} ${BACKGROUND_SCALE})
        add_background_test(${BENCHMARK}_long ${BENCHMARK}_embench)
    endif()
endforeach()
