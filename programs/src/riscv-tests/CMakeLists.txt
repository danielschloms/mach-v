set(ISA_TEST_DIR ${CMAKE_CURRENT_SOURCE_DIR}/riscv-tests/isa)
set(ISA_MACRO_DIR ${ISA_TEST_DIR}/macros/scalar)
set(ISA_ENV_DIR ${CMAKE_CURRENT_SOURCE_DIR}/riscv-tests/env/p)
# Patched copies of tests that don't work on the simulator as is, as
# patches/<suite>/<test>.S. See the header of each patch for the reason.
set(ISA_PATCH_DIR ${CMAKE_CURRENT_SOURCE_DIR}/patches)

# Add all tests of isa/<suite>, if the architecture has the extension. Further
# arguments are names of tests to leave out.
function(add_isa_suite SUITE EXTENSION)
    if(NOT EXTENSION IN_LIST ARCH_EXTENSIONS)
        message(STATUS "riscv-tests: skipping ${SUITE} (requires ${EXTENSION})")
        return()
    endif()
    set(EXCLUDED_TESTS ${ARGN})

    file(GLOB SOURCES CONFIGURE_DEPENDS ${ISA_TEST_DIR}/${SUITE}/*.S)
    foreach(SOURCE ${SOURCES})
        get_filename_component(NAME ${SOURCE} NAME_WE)
        if(NAME IN_LIST EXCLUDED_TESTS)
            continue()
        endif()
        if(EXISTS ${ISA_PATCH_DIR}/${SUITE}/${NAME}.S)
            set(SOURCE ${ISA_PATCH_DIR}/${SUITE}/${NAME}.S)
        endif()

        set(TEST ${NAME}_${SUITE})
        add_executable(${TEST} ${SOURCE})
        target_include_directories(${TEST} PRIVATE ${ISA_MACRO_DIR} ${ISA_ENV_DIR})
        target_link_options(${TEST} PRIVATE -nostartfiles -nostdlib -T${LDSCRIPT_NO_GP})
        add_disassembly(${TEST})
        add_simulator_tests(${TEST} ${TEST})
    endforeach()

    message(STATUS "riscv-tests: adding ${SUITE}")
endfunction()

# fence.i needs Zifencei
set(RV32UI_EXCLUDED "")
if(NOT "zifencei" IN_LIST ARCH_EXTENSIONS)
    list(APPEND RV32UI_EXCLUDED fence_i)
endif()

# Suites of the extensions supported by the simulator
add_isa_suite(rv32ui i ${RV32UI_EXCLUDED})
add_isa_suite(rv32um m)
add_isa_suite(rv32ua a)
add_isa_suite(rv32uc c)
add_isa_suite(rv32uf f)
# move uses fmv.x.d/fmv.d.x, which are RV64 only (left out upstream too)
add_isa_suite(rv32ud d move)
