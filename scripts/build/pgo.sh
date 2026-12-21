#!/usr/bin/env bash
set -euo pipefail

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$(dirname "$SCRIPTS_DIR")")"
BUILD_DIR="$PROJECT_ROOT_DIR/build"
EMBENCH_DIR="$PROJECT_ROOT_DIR/programs/build/src/embench-iot"
BENCH_SRC_DIR="$PROJECT_ROOT_DIR/programs/src/embench-iot/embench-iot/src"
EXE="$BUILD_DIR/src/mach-v"
EXE_INT="$BUILD_DIR/src/mach-v-interpreted"

TIMEOUT="${PGO_TIMEOUT:-120}"
TARGETS=""
SKIP_INTERPRETED=""
SKIP_JIT=""

usage() {
    cat <<EOF
Usage: scripts/build/pgo.sh <generate|use|all> [options]

Profile-Guided Optimization (PGO) for the host emulator binary.

The emulator's own code (run loop, instruction decode, MMU, JIT frontend)
runs for every translated instruction. GCC PGO instruments that host code,
trains it on the embench-iot benchmark suite, and then recompiles it with the
resulting profiles (-fprofile-use) so the hottest host paths are optimized.

Commands:
  generate   Build with -fprofile-generate and run the emulator over the
             embench-iot benchmarks to write .gcda profiles.
  use        Build with -fprofile-use against the collected profiles.
  all        generate, then use.

Options:
  --targets <b1 b2 ...>  Only run the listed benchmarks (default: all).
  --skip-interpreted     Do not run mach-v-interpreted while generating.
  --max-time <seconds>   Per-benchmark timeout (default: ${TIMEOUT}s).

The embench-iot programs must already be built (see scripts/build/pbuild.sh).
EOF
}

# List the benchmark names (the sub-directories of the embench-iot source).
get_benchmark_names() {
    local d
    for d in "$BENCH_SRC_DIR"/*; do
        [[ -d "$d" ]] || continue
        basename "$d"
    done | sort
}

# Run a single benchmark under one emulator, guarding against hangs/timeouts.
run_one() {
    local exe="$1"
    local binary="$2"
    local name="$3"
    if ! [[ -x "$exe" ]]; then
        >&2 echo "Error: $exe not found. Build the emulator first."
        exit 1
    fi
    if ! [[ -x "$binary" ]]; then
        >&2 echo "Warn: benchmark '$name' not found at $binary, skipping"
        return 0
    fi
    if timeout "$TIMEOUT" "$exe" "$binary" >/dev/null 2>&1; then
        echo "    [$name] ok ($(basename "$exe"))"
    else
        >&2 echo "Warn: [$name] failed or timed out under $(basename "$exe")"
    fi
}

# Delete stale profile data so the next generation starts clean.
clean_profiles() {
    find "$BUILD_DIR" -name '*.gcda' -delete 2>/dev/null || true
}

generate() {
    echo ">> Building with -fprofile-generate"
    bash "$SCRIPTS_DIR/tvbuild.sh" --pgo generate

    [[ -d "$EMBENCH_DIR" ]] || {
        >&2 echo "Error: benchmark binaries not found in $EMBENCH_DIR."
        >&2 echo "       Build them first with: scripts/build/pbuild.sh"
        exit 1
    }

    echo ">> Clearing stale profiles"
    clean_profiles

    if [[ -n "${TARGETS}" ]]; then
        benchmarks="${TARGETS}"
    else
        benchmarks="$(get_benchmark_names)"
    fi

    echo ">> Running emulator over embench-iot benchmarks"
    for name in ${benchmarks}; do
        binary="$EMBENCH_DIR/$name"
        echo "  - $name"
        # run_one "$EXE" "$binary" "$name"
        if [[ -z "${SKIP_JIT}" ]]; then
            run_one "$EXE" "$binary" "$name"
        fi
        if [[ -z "${SKIP_INTERPRETED}" ]]; then
            run_one "$EXE_INT" "$binary" "$name"
        fi
    done

    echo ">> Done. Profiles written next to the object files in $BUILD_DIR."
    echo "   Rebuild with the profiles: scripts/build/pgo.sh use"
}

use() {
    echo ">> Building with -fprofile-use"
    bash "$SCRIPTS_DIR/tvbuild.sh" --pgo use
    echo ">> PGO build complete."
}

while [[ $# -gt 0 ]]; do
    case $1 in
        generate | use | all)
            COMMAND="$1"
            shift
            ;;
        --targets)
            shift
            TARGETS="$1"
            shift
            ;;
        --skip-interpreted)
            SKIP_INTERPRETED=1
            shift
            ;;
        --skip-jit)
            SKIP_JIT=1
            shift
            ;;
        --max-time)
            TIMEOUT="$2"
            shift
            shift
            ;;
        -h | --help)
            usage
            exit 0
            ;;
        -*)
            >&2 echo "Unknown option $1"
            usage
            exit 1
            ;;
        *)
            >&2 echo "Unexpected argument $1"
            usage
            exit 1
            ;;
    esac
done

if [[ -z "${COMMAND:-}" ]]; then
    usage
    exit 1
fi

case "${COMMAND}" in
    generate)
        generate
        ;;
    use)
        use
        ;;
    all)
        generate
        use
        ;;
esac
