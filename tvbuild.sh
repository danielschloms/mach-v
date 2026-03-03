#!/usr/bin/env bash

PROJECT_ROOT_DIR=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )
BUILD_DIR=$PROJECT_ROOT_DIR/build

cmake -S $PROJECT_ROOT_DIR -B $BUILD_DIR
cmake --build $BUILD_DIR
