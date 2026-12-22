add_subdirectory(decoder)
add_subdirectory(elfloader)
add_subdirectory(jit)
add_subdirectory(mmu)
add_subdirectory(semihosting)

# Simulator with dynamic binary translation (JIT)
add_executable(mach-v main.cpp runner/dbt.cpp runner/exit.cpp)
target_link_libraries(mach-v PRIVATE
    decoder
    elfloader
    mmu
)

# Interpreting simulator
add_executable(mach-v-interpreted main.cpp runner/interpreter.cpp runner/exit.cpp)
target_compile_definitions(mach-v-interpreted PRIVATE INTERPRETED)
target_link_libraries(mach-v-interpreted PRIVATE
    decoder-interpreted
    elfloader
    mmu
)

# Video and keyboard devices
if(VIDEO)
    target_link_libraries(mach-v PRIVATE raylib_static)
    target_link_libraries(mach-v-interpreted PRIVATE raylib_static)
endif()

# Optional performance estimation (see cmake/perf.cmake). The generated source
# is part of the executables, as translated code calls its functions by name.
if(PERF_MODEL)
    foreach(TARGET decoder decoder-interpreted jit mach-v mach-v-interpreted)
        add_dependencies(${TARGET} perf_model_gen)
    endforeach()
    target_sources(mach-v PRIVATE ${PERF_MODEL_SOURCE})
    target_sources(mach-v-interpreted PRIVATE ${PERF_MODEL_SOURCE})
    target_sources(jit PRIVATE perf/emitter.cpp)
endif()

# Keep the executables at <build>/src, where scripts, ctest (programs/) and the
# docs expect them
set_target_properties(mach-v mach-v-interpreted PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/src
)
