# Run Cppcheck on every C++ file (included if ENABLE_CPPCHECK is ON)

find_program(CPPCHECK_EXECUTABLE cppcheck REQUIRED)

# Can also add from suppression list:
# --suppressions-list=<path/to/cppcheck-suppressions.txt>
set(CMAKE_CXX_CPPCHECK
    ${CPPCHECK_EXECUTABLE}
    --enable=all
    --error-exitcode=1
    --inline-suppr
    -i${CMAKE_SOURCE_DIR}/thirdparty
    -i${CMAKE_SOURCE_DIR}/build
    --suppress=*:*thirdparty/*
    --suppress=missingIncludeSystem
    --suppress=unusedFunction
)
