#!/usr/bin/env bash

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$(dirname "$SCRIPTS_DIR")")"
EXE="$PROJECT_ROOT_DIR/build/src/mach-v"
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
PROGRAMS_BIN_DIR="$PROGRAMS_DIR/build/src/embench-iot"
TARGET="crc32"
PERF=""

while [[ $# -gt 0 ]]; do
  case $1 in
    --target)
      TARGET="$2"
      shift
      shift
      ;;
    --perf)
      PERF="perf record -g "
      shift
      ;;
    -i)
      EXE="$EXE-interpreted"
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
COMMAND="$PERF$EXE $PROGRAM"
echo "${COMMAND}"
$COMMAND
