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
        set_property(TARGET ${TEST} APPEND PROPERTY LINK_DEPENDS ${LDSCRIPT_NO_GP})
        add_disassembly(${TEST})
        add_simulator_tests(${TEST} ${TEST})
    endforeach()

    message(STATUS "riscv-tests: adding ${SUITE}")
endfunction()

# The suites of the XLEN of RISCV_ARCH: rv32u* and rv32mi, or rv64u* and rv64mi
string(REGEX MATCH "^rv(32|64)" XLEN_MATCH "${RISCV_ARCH}")
set(XLEN ${CMAKE_MATCH_1})

# fence.i needs Zifencei
set(UI_EXCLUDED "")
if(NOT "zifencei" IN_LIST ARCH_EXTENSIONS)
    list(APPEND UI_EXCLUDED fence_i)
endif()
set(UD_EXCLUDED "")
if(XLEN EQUAL 32)
    # move uses fmv.x.d/fmv.d.x, which are RV64 only (left out upstream too)
    list(APPEND UD_EXCLUDED move)
endif()

# Suites of the extensions supported by the simulator
add_isa_suite(rv${XLEN}ui i ${UI_EXCLUDED})
if(NOT "fence_i" IN_LIST UI_EXCLUDED)
    # Open bug (TASKS T5.5): runs code from RAM, which is not executable
    set_tests_properties(fence_i_rv${XLEN}ui_jit fence_i_rv${XLEN}ui_int
        PROPERTIES LABELS known_bug)
endif()
add_isa_suite(rv${XLEN}um m)
add_isa_suite(rv${XLEN}ua a)
add_isa_suite(rv${XLEN}uc c)
add_isa_suite(rv${XLEN}uf f)
add_isa_suite(rv${XLEN}ud d ${UD_EXCLUDED})

# Machine mode: traps and CSRs
add_isa_suite(rv${XLEN}mi i)
# Open bugs (TASKS T5.2): these CSRs keep every value that is written
#   breakpoint: the triggers (tselect, tdata1), of which there are none
#   illegal, csr (RV64): mstatus.MPP, so S and U mode seem to exist
#   ma_fetch: misa.C, but C can not be turned off
#   mcsr: misa is 0
#   instret_overflow (RV32): minstret does not count
set(MI_KNOWN_BUGS breakpoint illegal ma_fetch mcsr)
if(XLEN EQUAL 32)
    list(APPEND MI_KNOWN_BUGS instret_overflow)
else()
    list(APPEND MI_KNOWN_BUGS csr)
endif()
foreach(NAME ${MI_KNOWN_BUGS})
    # illegal does not end
    set_tests_properties(${NAME}_rv${XLEN}mi_jit ${NAME}_rv${XLEN}mi_int
        PROPERTIES LABELS known_bug TIMEOUT 10)
endforeach()
