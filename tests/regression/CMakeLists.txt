# Directed tests for bugs that riscv-tests, embench and the vector tests do
# not catch: each one is a small assembly program (test.h) that exits through
# tohost with 0, or with the number of the failed check. Add one for every
# bug found that way, with the bug in its header comment.
#
# add_regression_test(<name> [RV64] [WILL_FAIL] [EXIT_STATUS] [OUTPUT <regex>]
#                     [INSTRUCTIONS <n>] [KNOWN_BUG <task>] [LINK_OPTIONS <option>...])
#   RV64          only built for RV64
#   WILL_FAIL     the simulator must end with an error (e.g.
#                 in its exit code); without it, the test passes only on the tohost
#                 exit with code 0 (so a silent stop fails too)
#   EXIT_STATUS   the simulator must exit with code 0, instead of the tohost
#                 exit (for programs that end through semihosting; OUTPUT and
#                 INSTRUCTIONS are not checked)
#   OUTPUT        what the program must print before it exits with code 0
#   INSTRUCTIONS  the instruction count (a regex) the statistics must report
#   KNOWN_BUG     an open bug (the TASKS.md item): the test fails until it is
#                 fixed. Labeled known_bug: ctest -LE known_bug leaves them out.
#                 Remove the option with the fix.

string(REGEX MATCH "^rv(32|64)" XLEN_MATCH "${RISCV_ARCH}")
set(XLEN ${CMAKE_MATCH_1})

function(add_regression_test NAME)
    cmake_parse_arguments(ARG "RV64;WILL_FAIL;EXIT_STATUS" "OUTPUT;INSTRUCTIONS;KNOWN_BUG" "LINK_OPTIONS" ${ARGN})
    if(ARG_RV64 AND NOT XLEN EQUAL 64)
        return()
    endif()

    set(TARGET ${NAME}_regression)
    add_executable(${TARGET} ${NAME}.S)
    target_include_directories(${TARGET} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_options(${TARGET} PRIVATE -nostartfiles -nostdlib -T${LDSCRIPT_NO_GP} ${ARG_LINK_OPTIONS})
    set_property(TARGET ${TARGET} APPEND PROPERTY LINK_DEPENDS ${LDSCRIPT_NO_GP})
    add_disassembly(${TARGET})
    add_simulator_tests(${TARGET} ${TARGET})

    foreach(TEST ${TARGET}_jit ${TARGET}_int)
        # A hang fails instead of blocking
        set_tests_properties(${TEST} PROPERTIES TIMEOUT 10)
        if(ARG_WILL_FAIL)
            set_tests_properties(${TEST} PROPERTIES WILL_FAIL TRUE)
        elseif(NOT ARG_EXIT_STATUS)
            set(EXPECTED "${ARG_OUTPUT}.*Writing to host, code 0\n")
            if(ARG_INSTRUCTIONS)
                string(APPEND EXPECTED ".*Executed ${ARG_INSTRUCTIONS} instructions")
            endif()
            set_tests_properties(${TEST} PROPERTIES PASS_REGULAR_EXPRESSION "${EXPECTED}")
        endif()
        if(ARG_KNOWN_BUG)
            set_tests_properties(${TEST} PROPERTIES LABELS known_bug)
        endif()
    endforeach()
endfunction()

# Fixed bugs
add_regression_test(jalr)
add_regression_test(shifts)
add_regression_test(rv64 RV64)
add_regression_test(nanbox)
add_regression_test(fmsub)
add_regression_test(exit_count INSTRUCTIONS 312)
add_regression_test(exit_compiled INSTRUCTIONS "[0-9]+")
add_regression_test(tohost_fsd)
# One iteration with 5 kinds of loads (RV64: 7)
if(XLEN EQUAL 64)
    set(N_READS 7)
else()
    set(N_READS 5)
endif()
string(REPEAT "only supports write\n[^\n]*" ${N_READS} READ_WARNINGS)
add_regression_test(load_x0 OUTPUT "${READ_WARNINGS}" INSTRUCTIONS "(74|86)") # RV32|RV64
add_regression_test(fp_memory)
add_regression_test(fp_moves)
add_regression_test(fp_sign)
add_regression_test(vector_registers)
add_regression_test(instruction_access_fault)
add_regression_test(memory_access_fault INSTRUCTIONS "(3070|3471)") # RV32|RV64
add_regression_test(access_fault_compiled)
add_regression_test(amo_misaligned)
add_regression_test(amo_fault_compiled)
add_regression_test(amo_compiled)
add_regression_test(lr_sc_compiled)
add_regression_test(vector_access_fault)
add_regression_test(vector_illegal INSTRUCTIONS "(4287|4418)") # RV32|RV64
add_regression_test(fetch_region_end LINK_OPTIONS -Wl,--section-start=.romend=0xffffc)
add_regression_test(fetch_region_cross LINK_OPTIONS -Wl,--section-start=.romend=0xffffc)
add_regression_test(illegal INSTRUCTIONS "(359|365)") # RV32|RV64
add_regression_test(reserved_rounding_mode INSTRUCTIONS "(1234|1308)") # RV32|RV64
add_regression_test(c_hints)
add_regression_test(csr_rd_rs1)
add_regression_test(csr_readonly)
add_regression_test(csr_missing)
add_regression_test(csr_zero)
add_regression_test(csr_mepc)
add_regression_test(csr_misa)
add_regression_test(csr_mstatus)
add_regression_test(csr_counters)
add_regression_test(csr_time)
add_regression_test(ecall)
add_regression_test(ecall_count INSTRUCTIONS 191)
add_regression_test(mret)
add_regression_test(mtvec_mode)
add_regression_test(ebreak INSTRUCTIONS 260)
add_regression_test(semihosting_exit WILL_FAIL)
add_regression_test(semihosting_exit_ok EXIT_STATUS)
add_regression_test(semihosting_exit_outside WILL_FAIL)
add_regression_test(semihosting_bounds)
add_regression_test(semihosting_print OUTPUT "\\[semihosting_print\\]")
add_regression_test(semihosting_close_features)
add_regression_test(semihosting_reopen)
add_regression_test(semihosting_read)

# The ELF loader: segments aligned to other page sizes (it only accepted the
# page size of the host), an odd entry address, and a program for another
# machine: the simulator itself (on an x86-64 or AArch64 host)
add_regression_test(elf_alignment LINK_OPTIONS -Wl,-z,max-page-size=0x10000)
add_regression_test(elf_entry LINK_OPTIONS -Wl,--entry=1)
foreach(MODE jit int)
    if(MODE STREQUAL "jit")
        set(SIMULATOR ${SIMULATOR_JIT})
    else()
        set(SIMULATOR ${SIMULATOR_INTERPRETED})
    endif()
    # Must be rejected, not run
    set_tests_properties(elf_entry_regression_${MODE} PROPERTIES
        PASS_REGULAR_EXPRESSION "entry address 0x00000001 is not aligned"
        FAIL_REGULAR_EXPRESSION "Writing to host")
    add_test(NAME elf_machine_regression_${MODE} COMMAND ${SIMULATOR} ${SIMULATOR})
    set_tests_properties(elf_machine_regression_${MODE} PROPERTIES
        TIMEOUT 10 PASS_REGULAR_EXPRESSION "is not a program for RV[0-9]+ \\(ELF machine")
    # Ends at the first trap, although the program has a handler
    add_test(NAME stop_on_trap_regression_${MODE}
        COMMAND ${SIMULATOR} --stop-on-trap $<TARGET_FILE:ebreak_regression>)
    set_tests_properties(stop_on_trap_regression_${MODE} PROPERTIES
        TIMEOUT 10 PASS_REGULAR_EXPRESSION "breakpoint \\(mcause 3, mtval 0x"
        FAIL_REGULAR_EXPRESSION "Writing to host")
endforeach()

# Open bugs
add_regression_test(fs_off)
add_regression_test(vs_off)
