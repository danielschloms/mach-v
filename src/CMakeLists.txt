find_path(LIBGCCJIT_INCLUDE libgccjit.h
    PATHS /usr/lib/gcc/x86_64-linux-gnu/*/include
)

# Headers used by (almost) all parts of the simulator: its own headers and the
# third party headers they include (ELFIO, softfloat types, libgccjit)
include_directories(
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/thirdparty/ELFIO
    ${PROJECT_SOURCE_DIR}/thirdparty/softfloat/berkeley-softfloat-3/source/include
    ${LIBGCCJIT_INCLUDE}
)

add_subdirectory(decoder)
add_subdirectory(elfloader)
add_subdirectory(jit)
add_subdirectory(mmu)
add_subdirectory(semihosting)

# Simulator with dynamic binary translation (JIT)
add_executable(mach-v main.cpp)
target_link_libraries(mach-v PRIVATE
    decoder
    elfloader
    mmu
    raylib_static
)
# Translated code calls functions of the simulator by name
set_target_properties(mach-v PROPERTIES ENABLE_EXPORTS TRUE)

# Interpreting simulator
add_executable(mach-v-interpreted main.cpp)
target_compile_definitions(mach-v-interpreted PRIVATE INTERPRETED)
target_link_libraries(mach-v-interpreted PRIVATE
    decoder-interpreted
    elfloader
    mmu
    raylib_static
)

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
