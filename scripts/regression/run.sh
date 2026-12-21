#!/usr/bin/env bash
# Performance regression check of the working tree against a commit: builds
# the commit into build-regression/ and runs all checks in a row (machine code
# diff of both binaries, JIT code diff, A/B benchmark of both binaries).

set -uo pipefail

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$(dirname "$SCRIPTS_DIR")")"

COMMIT="HEAD"
BUILD="build"
SCALE=20
JIT_SCALE=""
ROUNDS=5
BENCH=1
JIT_DIFF=1
PROGRAMS=""

usage() {
    cat <<EOF
Usage: scripts/regression/run.sh [options] [commit]

Builds <commit> (default: HEAD, the last commit) as the baseline and compares
the working tree with it. The baseline is checked out into a git worktree in
build-regression/checkout and built into build-regression/ with the CMake
options of the build directory it is compared with (so a commit from before a
script or option change builds the same way). The working tree's build is
brought up to date first. Then, in a row:

  1. scripts/regression/diff-handlers.py on mach-v-interpreted
  2. scripts/regression/diff-handlers.py on mach-v
  3. scripts/regression/diff-jit.py
  4. scripts/regression/ab-bench.py on mach-v-interpreted
  5. scripts/regression/ab-bench.py on mach-v

The output also goes to build-regression/report.txt. A summary at the end lists
each step as identical, differs, or failed. Exit status: 0 if every step ran
(differences are information, not errors), 1 if a step failed.

Options:
  -B, --build <dir>   Build directory of the working tree (default: build;
                      e.g. build-rv64). The baseline goes to build-regression
                      (build-regression-rv64 for build-rv64, and so on).
  --scale <n>         embench scale of the benchmarks (default: 20)
  --jit-scale <n>     embench scale of the mach-v benchmark (default: --scale;
                      1000 for JIT changes, which takes long)
  --rounds <n>        Benchmark rounds (default: 5)
  --programs <a,b>    Only these embench programs in the benchmarks
  --no-bench          Skip steps 4 and 5 (the code diffs take about a minute)
  --no-jit-diff       Skip step 3
  -h, --help          This help

Remove the baseline with: git worktree remove --force build-regression/checkout
EOF
}

while [[ $# -gt 0 ]]; do
    case $1 in
        -B|--build) BUILD="$2"; shift 2 ;;
        --scale) SCALE="$2"; shift 2 ;;
        --jit-scale) JIT_SCALE="$2"; shift 2 ;;
        --rounds) ROUNDS="$2"; shift 2 ;;
        --programs) PROGRAMS="$2"; shift 2 ;;
        --no-bench) BENCH=0; shift ;;
        --no-jit-diff) JIT_DIFF=0; shift ;;
        -h|--help) usage; exit 0 ;;
        -*) >&2 echo "Unknown option $1"; usage >&2; exit 1 ;;
        *) COMMIT="$1"; shift ;;
    esac
done
JIT_SCALE="${JIT_SCALE:-$SCALE}"

NEW_DIR="$PROJECT_ROOT_DIR/${BUILD%/}"
SUFFIX="${BUILD%/}"
SUFFIX="${SUFFIX#build}"
OLD_DIR="$PROJECT_ROOT_DIR/build-regression$SUFFIX"
CHECKOUT="$OLD_DIR/checkout"
CACHE="$NEW_DIR/CMakeCache.txt"

if [[ ! -f "$CACHE" ]]; then
    >&2 echo "Error: $NEW_DIR is not configured (scripts/build/tvbuild.sh first)"
    exit 1
fi
if ! SHA=$(git -C "$PROJECT_ROOT_DIR" rev-parse --verify --quiet "$COMMIT^{commit}"); then
    >&2 echo "Error: '$COMMIT' is not a commit"
    exit 1
fi
mkdir -p "$OLD_DIR"
REPORT="$OLD_DIR/report.txt"
exec > >(tee "$REPORT") 2>&1

section() {
    echo
    echo "=== $*"
}

cache_value() {
    sed -n "s/^$1:[A-Z]*=//p" "$CACHE" | head -n 1
}

# --- Baseline checkout ---

section "Baseline: $(git -C "$PROJECT_ROOT_DIR" log -1 --format='%h %s' "$SHA")"
if [[ ! -e "$CHECKOUT/.git" ]]; then
    git -C "$PROJECT_ROOT_DIR" worktree prune
    git -C "$PROJECT_ROOT_DIR" worktree add --detach "$CHECKOUT" "$SHA" || exit 1
else
    git -C "$CHECKOUT" checkout --quiet --detach --force "$SHA" || exit 1
fi

# Submodules the simulator build needs, cloned from the local checkouts (no
# network; also finds commits that are not pushed yet)
SUBMODULES=(mach-v/thirdparty/ELFIO mach-v/thirdparty/softvector
            mach-v/thirdparty/softfloat/berkeley-softfloat-3)
[[ "$(cache_value VIDEO)" == "ON" ]] && SUBMODULES+=(mach-v/thirdparty/raylib)
[[ -n "$(cache_value PERF_MODEL)" ]] && SUBMODULES+=(tools/M2-ISA-R-Perf)
for path in "${SUBMODULES[@]}"; do
    name=$(git -C "$CHECKOUT" config -f .gitmodules --get-regexp '^submodule\..*\.path$' \
           | awk -v p="$path" '$2 == p { sub(/^submodule\./, "", $1); sub(/\.path$/, "", $1); print $1 }')
    if [[ -z "$name" ]]; then
        continue # not a submodule in this commit
    fi
    git -C "$CHECKOUT" -c protocol.file.allow=always \
        -c "submodule.$name.url=$PROJECT_ROOT_DIR/$path" \
        submodule update --init --quiet -- "$path" || exit 1
done

# --- Builds ---

section "Build the working tree ($BUILD)"
cmake --build "$NEW_DIR" -j"$(nproc)" | tail -n 3
[[ ${PIPESTATUS[0]} -eq 0 ]] || exit 1

section "Build the baseline (build-regression$SUFFIX)"
CMAKE_ARGS=(-G "$(cache_value CMAKE_GENERATOR)")
for key in CMAKE_BUILD_TYPE CMAKE_C_COMPILER CMAKE_CXX_COMPILER PRINT_ASM PRINT_RW NO_MMU VIDEO \
           XLEN VLEN PGO MEMORY_ROM_BASE MEMORY_RAM_BASE PERF_MODEL PERF_VARIANT PERF_TRACE PERF_DEFINES; do
    if grep -q "^$key:" "$CACHE"; then
        CMAKE_ARGS+=("-D$key=$(cache_value "$key")")
    fi
done
# Options the baseline does not know yet only cause a warning
cmake -S "$CHECKOUT" -B "$OLD_DIR" --no-warn-unused-cli "${CMAKE_ARGS[@]}" > "$OLD_DIR/configure.log" 2>&1 \
    || { cat "$OLD_DIR/configure.log"; exit 1; }
cmake --build "$OLD_DIR" -j"$(nproc)" | tail -n 3
[[ ${PIPESTATUS[0]} -eq 0 ]] || exit 1

# --- Checks ---

XLEN="$(cache_value XLEN)"
PROGRAMS_BUILD="build"
[[ "$XLEN" == "64" ]] && PROGRAMS_BUILD="build-rv64"
PROGRAM_ARGS=()
[[ -n "$PROGRAMS" ]] && PROGRAM_ARGS=(--programs "$PROGRAMS")

SUMMARY=()
FAILED=0
# step <title> <command...>: runs it; exit status 0 identical, 1 differs, 3
# not comparable (the baseline is too old)
step() {
    local title="$1"
    shift
    section "$title"
    "$@"
    case $? in
        0) SUMMARY+=("identical  $title") ;;
        1) SUMMARY+=("differs    $title") ;;
        3) SUMMARY+=("n/a        $title (the baseline cannot do it)") ;;
        *) SUMMARY+=("FAILED     $title"); FAILED=1 ;;
    esac
}
# bench <title> <command...>: a benchmark has no "identical"
bench() {
    local title="$1"
    shift
    section "$title"
    if "$@"; then
        SUMMARY+=("ran        $title (see the total line)")
    else
        SUMMARY+=("FAILED     $title")
        FAILED=1
    fi
}

step "Machine code: mach-v-interpreted" \
    "$SCRIPTS_DIR/diff-handlers.py" "$OLD_DIR/src/mach-v-interpreted" "$NEW_DIR/src/mach-v-interpreted"
step "Machine code: mach-v" \
    "$SCRIPTS_DIR/diff-handlers.py" "$OLD_DIR/src/mach-v" "$NEW_DIR/src/mach-v"
if [[ "$JIT_DIFF" -eq 1 ]]; then
    step "JIT code (-s -t 1)" \
        "$SCRIPTS_DIR/diff-jit.py" --xlen "$XLEN" "$OLD_DIR/src/mach-v" "$NEW_DIR/src/mach-v"
fi
if [[ "$BENCH" -eq 1 ]]; then
    bench "A/B benchmark: mach-v-interpreted, embench x$SCALE" \
        "$SCRIPTS_DIR/ab-bench.py" --build "$PROGRAMS_BUILD" --scale "$SCALE" --rounds "$ROUNDS" \
        "${PROGRAM_ARGS[@]}" "$OLD_DIR/src/mach-v-interpreted" "$NEW_DIR/src/mach-v-interpreted"
    bench "A/B benchmark: mach-v, embench x$JIT_SCALE" \
        "$SCRIPTS_DIR/ab-bench.py" --build "$PROGRAMS_BUILD" --scale "$JIT_SCALE" --rounds "$ROUNDS" \
        "${PROGRAM_ARGS[@]}" "$OLD_DIR/src/mach-v" "$NEW_DIR/src/mach-v"
fi

section "Summary: working tree ($BUILD) against $(git -C "$PROJECT_ROOT_DIR" log -1 --format='%h' "$SHA")"
if ! git -C "$PROJECT_ROOT_DIR" diff --quiet --ignore-submodules=untracked "$SHA" -- mach-v CMakeLists.txt cmake; then
    echo "(the simulator sources differ from the baseline)"
else
    echo "(the simulator sources are the same as in the baseline)"
fi
printf '  %s\n' "${SUMMARY[@]}"
echo "Report: $REPORT"
exit "$FAILED"
