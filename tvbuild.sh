#!/usr/bin/env bash

PROJECT_ROOT_DIR=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )
BUILD_DIR=$PROJECT_ROOT_DIR/build

PRINT_ASM="Off"
BUILD_TYPE="Release"
INTERPRETED="Off"
NO_BT_MAP="Off"
NATIVE="Off"

while [[ $# -gt 0 ]]; do
    case $1 in
        -d)
            BUILD_TYPE="Debug"
            shift
            ;;
        -p)
            PRINT_ASM="On"
            shift
            ;;
        -i)
            INTERPRETED="On"
            shift
            ;;
        -nbtm)
            NO_BT_MAP="On"
            shift
            ;;
        --native)
            NATIVE="On"
            shift
            ;;
        *)
            shift
            ;;
    esac
done

CMAKE_ARGS="-DPRINT_ASM=${PRINT_ASM}"
CMAKE_ARGS+=" -DCMAKE_BUILD_TYPE=${BUILD_TYPE}"
CMAKE_ARGS+=" -DINTERPRETED=${INTERPRETED}"
CMAKE_ARGS+=" -DNO_BT_MAP=${NO_BT_MAP}"
CMAKE_ARGS+=" -DNATIVE=${NATIVE}"

cmake -S $PROJECT_ROOT_DIR -B $BUILD_DIR $CMAKE_ARGS
cmake --build $BUILD_DIR
