#!/usr/bin/env bash

PROJECT_ROOT_DIR=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )
BUILD_DIR=$PROJECT_ROOT_DIR/build
CMAKE_ARGS=""

while [[ $# -gt 0 ]]; do
    case $1 in
        -d)
            CMAKE_ARGS="$CMAKE_ARGS -DCMAKE_BUILD_TYPE=Debug"
            shift
            ;;
        *)
            shift
            ;;
    esac
done

cmake -S $PROJECT_ROOT_DIR -B $BUILD_DIR $CMAKE_ARGS
cmake --build $BUILD_DIR
