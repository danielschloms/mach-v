# Optional performance estimation, see include/perf/perf.hpp.
#
# PERF_MODEL is a CorePerfDSL description (e.g.
# processor-models/cv32e40p/CV32E40P.corePerfDsl). It is run through the C
# preprocessor, then M2-ISA-R-Perf (backend machv_jit) generates
# perf_model.hpp/.cpp into the build directory. Model links
# ("<model>/external_models/...", "common/...") are relative to
# PERF_MODEL_INCLUDE_DIR (default: processor-models, the parent of the
# directory of PERF_MODEL).

set(PERF_GEN_DIR ${CMAKE_BINARY_DIR}/perf)
set(PERF_GENERATOR_DIR ${PROJECT_SOURCE_DIR}/tools/M2-ISA-R-Perf)

get_filename_component(PERF_MODEL_ABS "${PERF_MODEL}" ABSOLUTE BASE_DIR ${PROJECT_SOURCE_DIR})
if(NOT EXISTS ${PERF_MODEL_ABS})
    message(FATAL_ERROR "PERF_MODEL ${PERF_MODEL_ABS} does not exist")
endif()
get_filename_component(PERF_MODEL_DIR ${PERF_MODEL_ABS} DIRECTORY)
if(NOT PERF_MODEL_INCLUDE_DIR)
    get_filename_component(PERF_MODEL_INCLUDE_DIR ${PERF_MODEL_DIR} DIRECTORY)
endif()

# Python with the requirements of M2-ISA-R-Perf (see its README)
if(NOT PERF_PYTHON)
    if(EXISTS ${PERF_GENERATOR_DIR}/venv/bin/python)
        set(PERF_PYTHON ${PERF_GENERATOR_DIR}/venv/bin/python)
    else()
        find_program(PERF_PYTHON python3 REQUIRED)
    endif()
endif()

set(PERF_VARIANT_ARGS "")
if(PERF_VARIANT)
    set(PERF_VARIANT_ARGS --variant ${PERF_VARIANT})
endif()

file(GLOB PERF_MODEL_DEPENDS CONFIGURE_DEPENDS ${PERF_MODEL_DIR}/*.corePerfDsl)
file(GLOB_RECURSE PERF_GENERATOR_DEPENDS CONFIGURE_DEPENDS ${PERF_GENERATOR_DIR}/m2isar_perf/*.py)

set(PERF_MODEL_PREPROCESSED ${PERF_GEN_DIR}/model.corePerfDsl)
set(PERF_MODEL_HEADER ${PERF_GEN_DIR}/perf_model.hpp)
set(PERF_MODEL_SOURCE ${PERF_GEN_DIR}/perf_model.cpp)

# Definitions of the model configuration (PERF_DEFINES), also for the C++ models
set(PERF_DEFINE_FLAGS "")
foreach(def IN LISTS PERF_DEFINES)
    list(APPEND PERF_DEFINE_FLAGS "-D${def}")
endforeach()

add_custom_command(
    OUTPUT ${PERF_MODEL_HEADER} ${PERF_MODEL_SOURCE}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${PERF_GEN_DIR}
    # Descriptions may use #include and #define
    COMMAND ${CMAKE_C_COMPILER} -E -P -x c -I${PERF_MODEL_DIR} ${PERF_DEFINE_FLAGS} ${PERF_MODEL_ABS} -o ${PERF_MODEL_PREPROCESSED}
    COMMAND ${PERF_PYTHON} ${PERF_GENERATOR_DIR}/m2isar_perf/run.py ${PERF_MODEL_PREPROCESSED}
            ${PERF_VARIANT_ARGS}
            --instr_dict ${PROJECT_SOURCE_DIR}/scripts/codegen/instr_dict_rv${XLEN}.json
            -o ${PERF_GEN_DIR}
    DEPENDS ${PERF_MODEL_ABS} ${PERF_MODEL_DEPENDS} ${PERF_GENERATOR_DEPENDS}
            ${PROJECT_SOURCE_DIR}/scripts/codegen/instr_dict_rv${XLEN}.json
    COMMENT "Generating performance model from ${PERF_MODEL}"
    VERBATIM
)
add_custom_target(perf_model_gen DEPENDS ${PERF_MODEL_HEADER} ${PERF_MODEL_SOURCE})

add_compile_definitions(MACHV_PERF ${PERF_DEFINES})
if(PERF_TRACE)
    add_compile_definitions(MACHV_PERF_TRACE)
endif()
include_directories(${PERF_GEN_DIR} ${PERF_MODEL_INCLUDE_DIR})
message(STATUS "Performance model: ${PERF_MODEL}")
