#!/usr/bin/env bash

PROJECT_ROOT_DIR=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )
EXE="$PROJECT_ROOT_DIR/build/src/toy-v"
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
PROGRAMS_BIN_DIR="$PROGRAMS_DIR/build/src"
TARGET="simple_asm_32"

while [[ $# -gt 0 ]]; do
  case $1 in
    --target)
      TARGET="$2"
      shift
      shift
      ;;
    -i)
      OPTIONS="$OPTIONS -i"
      shift
      ;;
    -*|--*)
      >&2 echo "Unknown option $1"
      exit 1
      ;;
    *)
      POSITIONAL_ARGS+=("$1") # save positional arg
      shift # past argument
      ;;
  esac
done

PROGRAM="$PROGRAMS_BIN_DIR/$TARGET"

$EXE $PROGRAM $OPTIONS

