macro(add_set SET SUFFIX)
    set(MACRO_DIR ${ISA_TEST_DIR}/macros/scalar)
    set(P_ENV_DIR ${CMAKE_CURRENT_SOURCE_DIR}/riscv-tests/env/p)
    foreach(SOURCE ${SET})
        message("Adding test ${SOURCE}")
        get_filename_component(FNAME ${SOURCE} NAME_WE)
        set(TEST ${FNAME}_${SUFFIX})
        message("${TEST}")
        add_executable(${TEST} ${SOURCE})
        target_include_directories(${TEST} PRIVATE
            ${MACRO_DIR}
            ${P_ENV_DIR}
        )
        target_link_options(${TEST} PRIVATE
            "-nostartfiles"
            "-nostdlib"
            "-T${LDSCRIPT_NO_GP}"
        )
        add_custom_command(TARGET ${TEST}
            POST_BUILD
            COMMAND ${CMAKE_OBJDUMP} -D ${TEST} > ${TEST}_dump.txt
        )
        add_test(NAME ${TEST}_jit
            COMMAND
            ${SIMULATOR_JIT}
            ${CMAKE_CURRENT_BINARY_DIR}/${TEST}
            WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        )
        add_test(NAME ${TEST}_int
            COMMAND
            ${SIMULATOR_INTERPRETED}
            ${CMAKE_CURRENT_BINARY_DIR}/${TEST}
            WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        )
    endforeach()
endmacro()

set(ISA_TEST_DIR ${CMAKE_CURRENT_SOURCE_DIR}/riscv-tests/isa)

file(GLOB RV32UI_SOURCES CONFIGURE_DEPENDS ${ISA_TEST_DIR}/rv32ui/*.S)
# file(GLOB RV32UF_SOURCES CONFIGURE_DEPENDS ${ISA_TEST_DIR}/rv32uf/*.S)

add_set("${RV32UI_SOURCES}" "rv32ui")
# add_set("${RV32UF_SOURCES}" "rv32uf")

