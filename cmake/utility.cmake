# Sets RESULT to the names of the subdirectories of DIR
function(list_subdirs RESULT DIR)
    file(GLOB CHILDREN RELATIVE ${DIR} ${DIR}/*)
    set(SUBDIRS "")
    foreach(CHILD ${CHILDREN})
        if(IS_DIRECTORY ${DIR}/${CHILD})
            list(APPEND SUBDIRS ${CHILD})
        endif()
    endforeach()
    set(${RESULT} ${SUBDIRS} PARENT_SCOPE)
endfunction()

# Parse a RISC-V ISA string into a list of lowercase extensions, e.g.
# rv32imf_zicsr_zifencei -> i;m;f;zicsr;zifencei. G is expanded.
function(riscv_arch_extensions ARCH OUT_VAR)
    string(TOLOWER "${ARCH}" ARCH)
    if(NOT ARCH MATCHES "^rv(32|64)([a-z]*)(_.*)?$")
        message(FATAL_ERROR "Invalid RISC-V architecture string '${ARCH}'")
    endif()
    set(SINGLE_LETTER "${CMAKE_MATCH_2}")
    set(MULTI_LETTER "${CMAKE_MATCH_3}")

    string(REGEX MATCHALL "[a-z]" EXTENSIONS "${SINGLE_LETTER}")
    if("g" IN_LIST EXTENSIONS)
        # G is shorthand for IMAFD_Zicsr_Zifencei
        list(REMOVE_ITEM EXTENSIONS g)
        list(APPEND EXTENSIONS i m a f d zicsr zifencei)
    endif()

    string(REPLACE "_" ";" MULTI_LETTER "${MULTI_LETTER}")
    list(APPEND EXTENSIONS ${MULTI_LETTER})
    list(REMOVE_ITEM EXTENSIONS "")
    list(REMOVE_DUPLICATES EXTENSIONS)
    set(${OUT_VAR} "${EXTENSIONS}" PARENT_SCOPE)
endfunction()
