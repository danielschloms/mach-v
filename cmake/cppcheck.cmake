option(ENABLE_CPPCHECK "Enable Cppcheck static analysis" OFF)

if(ENABLE_CPPCHECK)
    find_program(CPPCHECK_EXECUTABLE cppcheck REQUIRED)

    # Can also add from suppression list:
    # --suppressions-list=<path/to/cppcheck-suppressions.txt>
    set(CPPCHECK_OPTIONS
        --enable=all
        --error-exitcode=1
        --inline-suppr
        -i${CMAKE_SOURCE_DIR}/thirdparty
        -i${CMAKE_SOURCE_DIR}/build
        --suppress=*:*thirdparty/*
        --suppress=missingIncludeSystem
        --suppress=unusedFunction
    )

    set(CMAKE_CXX_CPPCHECK
        ${CPPCHECK_EXECUTABLE}
        ${CPPCHECK_OPTIONS}
    )

endif()
