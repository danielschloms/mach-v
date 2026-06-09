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
        --reldeb)
            BUILD_TYPE="RelWithDebugInfo"
            shift
            ;;
        -p)
            PRINT_ASM="On"
            shift
            ;;
        --native)
            NATIVE="On"
            shift
            ;;
        -* | --*)
            >&2 echo "Unknown option $1"
            exit 1
            ;;
    esac
done

CMAKE_ARGS="-DPRINT_ASM=${PRINT_ASM}"
CMAKE_ARGS+=" -DCMAKE_BUILD_TYPE=${BUILD_TYPE}"
CMAKE_ARGS+=" -DNATIVE=${NATIVE}"

cmake -S $PROJECT_ROOT_DIR -B $BUILD_DIR $CMAKE_ARGS
cmake --build $BUILD_DIR
