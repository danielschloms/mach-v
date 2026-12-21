# Run Cppcheck on every C++ file (included if ENABLE_CPPCHECK is ON)

find_program(CPPCHECK_EXECUTABLE cppcheck REQUIRED)

# Can also add from suppression list:
# --suppressions-list=<path/to/cppcheck-suppressions.txt>
set(CMAKE_CXX_CPPCHECK
    ${CPPCHECK_EXECUTABLE}
    --enable=all
    --check-level=exhaustive
    --error-exitcode=1
    --inline-suppr
    -i${CMAKE_SOURCE_DIR}/tools
    -i${CMAKE_SOURCE_DIR}/mach-v/thirdparty
    -i${CMAKE_SOURCE_DIR}/build
    --suppress=*:*tools/*
    --suppress=*:*mach-v/thirdparty/*
    --suppress=missingIncludeSystem
    --suppress=unusedFunction
    # Suppressions that match nothing: the options above in files without such
    # findings, and inline ones for findings of other cppcheck versions
    --suppress=unmatchedSuppression
)
