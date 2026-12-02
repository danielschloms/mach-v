#!/usr/bin/env bash
# Runs the embench-iot benchmarks on mach-v (JIT modes and interpreter) and
# QEMU, and writes Markdown tables of the results. See --help.
set -uo pipefail

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$SCRIPTS_DIR")"
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"

EXE_JIT="$PROJECT_ROOT_DIR/build/src/mach-v"
EXE_INT="$PROJECT_ROOT_DIR/build/src/mach-v-interpreted"
EMBENCH_DIR="$PROGRAMS_DIR/build/src/embench-iot"
EMBENCH_QEMU_DIR="$PROGRAMS_DIR/build-qemu/src/embench-iot"
BENCH_SRC_DIR="$PROGRAMS_DIR/src/embench-iot/embench-iot/src"

QEMU="${QEMU:-qemu-system-riscv32}"
# The QEMU-linked benchmarks (build-qemu) use the 'virt' RAM base 0x80000000
# and exit through semihosting. -cpu is added by qemu_cpu().
QEMU_ARGS=(-machine virt -m 256M -bios none -nographic -semihosting-config enable=on,target=native)

OUT_FILE="$PROJECT_ROOT_DIR/bench-results.md"
TARGETS=()
RUNS_QEMU="${RUNS_QEMU:-3}"
RUNS_MACHV="${RUNS_MACHV:-3}"
BENCH_TIMEOUT="${BENCH_TIMEOUT:-300}"
# Compile thresholds of the tiered (background compilation) JIT runs
THRESHOLDS="${THRESHOLDS:-1 10 100 1000}"

usage() {
    cat <<EOF
Usage: scripts/bench.sh [options]

Runs every embench-iot benchmark on mach-v and qemu-system-riscv32, and writes
Markdown tables to the result file (also printed to stdout). Timings are
medians over several runs.

mach-v modes:
  sync     JIT, every re-entered block is compiled on the execution thread
           (MACHV_SYNC_COMPILE=1 MACHV_COMPILE_THRESHOLD=1).
  t<n>     JIT, tiered: a block is compiled in the background once it has
           executed n instructions (MACHV_COMPILE_THRESHOLD=n), for each n in
           THRESHOLDS (default: $THRESHOLDS).
  interp   mach-v-interpreted.

Options:
  --targets <b1 ...>  Run only the listed benchmarks (default: all).
  --out <file>        Result file (default: $OUT_FILE).
  --runs <n>          QEMU runs per benchmark (default: $RUNS_QEMU).
  --runs-machv <n>    mach-v runs per benchmark and mode (default: $RUNS_MACHV).
  -h, --help          Show this help.

Environment: QEMU (binary), RUNS_QEMU, RUNS_MACHV, THRESHOLDS, BENCH_TIMEOUT
(seconds per run, default 300; a run that times out counts as failed).

The simulator and the benchmarks are built on demand with scripts/tvbuild.sh
and scripts/pbuild.sh (QEMU layout: scripts/pbuild.sh --qemu).
EOF
}

# --- Helpers -----------------------------------------------------------------

# Runs "$@" with the timeout. --foreground and stdin from /dev/null keep
# qemu -nographic and the terminal devices of mach-v from being stopped
# (SIGTTOU/SIGTTIN) when the script runs in the background.
run_limited() {
    timeout --foreground "$BENCH_TIMEOUT" "$@" </dev/null
}

# Median of the numeric arguments ("NA" if there are none).
median() {
    printf '%s\n' "$@" | grep -E '^[0-9.]+$' | sort -g |
        awk '{v[NR]=$1} END{if(NR) printf "%.2f", v[int((NR+1)/2)]; else printf "NA"}'
}

# Prints the number in mach-v output ($1) matched by the regex $2, in which
# "N" stands for the number.
field() {
    local re="${2//N/([0-9.]+)}"
    [[ "$1" =~ $re ]] && echo "${BASH_REMATCH[1]}"
}

# a / b with 2 decimals, or "NA".
ratio() {
    awk -v a="$1" -v b="$2" 'BEGIN{if(a+0>0 && b+0>0) printf "%.2f", a/b; else printf "NA"}'
}

# QEMU -cpu matching the RISCV_ARCH of programs/build-qemu. Without the vector
# extension, vector instructions trap and the guest loops in its trap handler.
qemu_cpu() {
    local arch cpu="rv32"
    arch="$(sed -n 's/^RISCV_ARCH:[A-Z]*=//p' "$PROGRAMS_DIR/build-qemu/CMakeCache.txt" 2>/dev/null |
        tr '[:upper:]' '[:lower:]')"
    if [[ "$arch" =~ _(zve32x|zve32f)(_|$) ]]; then
        cpu+=",${BASH_REMATCH[1]}=true"
    elif [[ "$arch" =~ ^rv32[a-z]*v ]]; then
        cpu+=",v=true"
    fi
    [[ "$arch" =~ _zvl([0-9]+)b ]] && cpu+=",vlen=${BASH_REMATCH[1]}"
    echo "$cpu"
}

ensure_built() {
    if [[ ! -x "$EXE_JIT" || ! -x "$EXE_INT" ]]; then
        echo ">> Building mach-v" >&2
        bash "$SCRIPTS_DIR/tvbuild.sh" >&2
    fi
    [[ -d "$EMBENCH_DIR" ]] || bash "$SCRIPTS_DIR/pbuild.sh" >&2
    [[ -d "$EMBENCH_QEMU_DIR" ]] || bash "$SCRIPTS_DIR/pbuild.sh" --qemu >&2
}

# --- Measurements ------------------------------------------------------------

# Results, keyed "<benchmark>,<column>"
declare -A R

# Runs a JIT mode ($2, environment assignments in $3...) on benchmark $1
# RUNS_MACHV times. Stores the median MIPS (and SIM MIPS), and the block counts
# of the last run.
measure_jit() {
    local bench="$1" mode="$2" out i
    shift 2
    local -a mips=() sim=()
    for ((i = 0; i < RUNS_MACHV; i++)); do
        out="$(run_limited env "$@" "$EXE_JIT" "$EMBENCH_DIR/$bench" 2>&1)"
        mips+=("$(field "$out" '\] N MIPS')")
        sim+=("$(field "$out" '\] N SIM MIPS')")
    done
    R[$bench,$mode]="$(median "${mips[@]}")"
    R[$bench,$mode-sim]="$(median "${sim[@]}")"
    R[$bench,instr]="$(field "$out" 'Executed N instructions')"
    R[$bench,created]="$(field "$out" 'Created N blocks')"
    R[$bench,$mode-blocks]="$(field "$out" 'Compiled blocks: N') / $(field "$out" 'Executed blocks: N')"
}

measure() {
    local bench="$1" n i s e out
    local -a mips=() qemu=()

    measure_jit "$bench" sync MACHV_SYNC_COMPILE=1 MACHV_COMPILE_THRESHOLD=1
    for n in $THRESHOLDS; do
        measure_jit "$bench" "t$n" MACHV_COMPILE_THRESHOLD="$n"
    done

    for ((i = 0; i < RUNS_MACHV; i++)); do
        out="$(run_limited "$EXE_INT" "$EMBENCH_DIR/$bench" 2>&1)"
        mips+=("$(field "$out" '\] N MIPS')")
    done
    R[$bench,interp]="$(median "${mips[@]}")"

    # QEMU: mach-v's instruction count / wall time of the whole QEMU run
    for ((i = 0; i < RUNS_QEMU; i++)); do
        s=$(date +%s.%N)
        run_limited "$QEMU" "${QEMU_ARGS[@]}" -cpu "$QEMU_CPU" -kernel "$EMBENCH_QEMU_DIR/$bench" \
            >/dev/null 2>&1 || continue
        e=$(date +%s.%N)
        qemu+=("$(awk -v n="${R[$bench,instr]}" -v s="$s" -v e="$e" 'BEGIN{printf "%.2f", n/((e-s)*1e6)}')")
    done
    R[$bench,qemu]="$(median "${qemu[@]}")"
}

# --- Output ------------------------------------------------------------------

# Prints a Markdown table: header cells, then one row per benchmark from the
# function $1, which gets the benchmark name.
table() {
    local row_fn="$1" bench
    local -a cells
    shift
    local -a header=("$@")
    printf '| %s ' "${header[@]}"
    printf '|\n|---'
    printf '|--:%.0s' "${header[@]:1}"
    printf '|\n'
    for bench in "${BENCHES[@]}"; do
        mapfile -t cells < <("$row_fn" "$bench")
        printf '| %s ' "$bench" "${cells[@]}"
        printf '|\n'
    done
    echo
}

row_mips() {
    local b="$1" m
    printf '%s\n' "${R[$b,instr]:-NA}" "${R[$b,interp]}" "${R[$b,qemu]}" "${R[$b,sync]}" "${R[$b,sync-sim]}"
    for m in "${MODES[@]:1}"; do echo "${R[$b,$m]}"; done
}

row_speedup() {
    local b="$1" m
    for m in "${MODES[@]}"; do ratio "${R[$b,$m]}" "${R[$b,interp]}"; echo; done
}

row_blocks() {
    local b="$1" m
    echo "${R[$b,created]:-NA}"
    for m in "${MODES[@]}"; do echo "${R[$b,$m-blocks]}"; done
}

report() {
    cat <<EOF
# embench-iot benchmark comparison

- Date: $(date '+%Y-%m-%d %H:%M'), host: $(uname -srm)
- mach-v: \`$(git -C "$PROJECT_ROOT_DIR" rev-parse --short HEAD)\`$(git -C "$PROJECT_ROOT_DIR" diff --quiet HEAD -- mach-v || echo " (modified)")
- QEMU: $("$QEMU" --version | head -1), \`-cpu $QEMU_CPU\`
- Runs: $RUNS_MACHV per mach-v mode, $RUNS_QEMU for QEMU (medians)
- Modes: \`sync\`: JIT, every re-entered block is compiled on the execution thread
  (\`MACHV_SYNC_COMPILE=1 MACHV_COMPILE_THRESHOLD=1\`). \`t<n>\`: JIT, tiered, a block is
  compiled in the background after it has executed n instructions (\`MACHV_COMPILE_THRESHOLD=n\`).
  \`interp\`: mach-v-interpreted. \`qemu\`: qemu-system-riscv32 (TCG), mach-v's instruction count / QEMU wall time.

## MIPS

\`sync sim\` excludes the compilation time.

EOF
    table row_mips Benchmark Instructions interp qemu sync "sync sim" "${MODES[@]:1}"

    echo "## Speedup of the JIT over the interpreter"
    echo
    table row_speedup Benchmark "${MODES[@]}"

    echo "## JIT blocks: compiled / executed"
    echo
    echo "Compiled: compiled before the program exited. Executed: ran as native code at least once (last run)."
    echo
    table row_blocks Benchmark created "${MODES[@]}"
}

# --- Main --------------------------------------------------------------------

while [[ $# -gt 0 ]]; do
    case $1 in
        --targets)
            shift
            while [[ $# -gt 0 && "$1" != -* ]]; do
                TARGETS+=("$1")
                shift
            done
            ;;
        --out) OUT_FILE="$2"; shift 2 ;;
        --runs) RUNS_QEMU="$2"; shift 2 ;;
        --runs-machv) RUNS_MACHV="$2"; shift 2 ;;
        -h | --help) usage; exit 0 ;;
        *) echo "Unknown argument $1" >&2; usage; exit 1 ;;
    esac
done

if [[ ${#TARGETS[@]} -eq 0 ]]; then
    for d in "$BENCH_SRC_DIR"/*/; do
        TARGETS+=("$(basename "$d")")
    done
fi

MODES=(sync)
for n in $THRESHOLDS; do MODES+=("t$n"); done

ensure_built
QEMU_CPU="$(qemu_cpu)"

BENCHES=()
for bench in "${TARGETS[@]}"; do
    if [[ ! -x "$EMBENCH_DIR/$bench" ]]; then
        echo "Warn: benchmark '$bench' missing at $EMBENCH_DIR/$bench, skipping" >&2
        continue
    fi
    echo ">> $bench" >&2
    measure "$bench"
    BENCHES+=("$bench")
done

report | tee "$OUT_FILE"
echo
echo ">> Results written to $OUT_FILE"
