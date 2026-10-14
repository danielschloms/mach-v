#!/usr/bin/env bash

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$SCRIPTS_DIR")"
BUILD_DIR=$PROJECT_ROOT_DIR/build

PRINT_ASM="Off"
PRINT_RW="Off"
BUILD_TYPE="Release"
GENERATOR="Ninja"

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
        -pp)
            PRINT_ASM="On"
            PRINT_RW="On"
            shift
            ;;
        --generator | -g)
            GENERATOR="$2"
            shift
            shift
            ;;
        -* | --*)
            >&2 echo "Unknown option $1"
            exit 1
            ;;
    esac
done

CMAKE_ARGS="-DCMAKE_BUILD_TYPE=${BUILD_TYPE}"
CMAKE_ARGS+=" -G ${GENERATOR}"
# CMAKE_ARGS+=" -DPRINT_ASM=${PRINT_ASM}"
# CMAKE_ARGS+=" -DPRINT_RW=${PRINT_RW}"

cmake -S $PROJECT_ROOT_DIR -B $BUILD_DIR $CMAKE_ARGS
cmake --build $BUILD_DIR -j$(nproc)
