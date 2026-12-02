#!/usr/bin/env bash
set -uo pipefail

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$SCRIPTS_DIR")"

BUILD_DIR="$PROJECT_ROOT_DIR/build"
EXE_MACHV="$BUILD_DIR/src/mach-v"
EXE_INT="$BUILD_DIR/src/mach-v-interpreted"

PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
EMBENCH_MACHV_DIR="$PROGRAMS_DIR/build/src/embench-iot"
EMBENCH_QEMU_DIR="$PROGRAMS_DIR/build-qemu/src/embench-iot"

QEMU="${QEMU:-qemu-system-riscv32}"
# QEMU 'virt' RAM base is 0x80000000; the QEMU-linked benchmarks (build-qemu)
# are linked against that base with semihosting exit. The CPU (-cpu) is derived
# from the architecture of the QEMU build, see qemu_cpu().
QEMU_CONF="-machine virt -m 256M -bios none -nographic -semihosting-config enable=on,target=native"

# Seconds after which a single simulator run is aborted (and reported as
# failed), so a guest that never exits cannot hang the benchmark
BENCH_TIMEOUT="${BENCH_TIMEOUT:-300}"

# Runs "$@" with the timeout. --foreground keeps the command in the terminal's
# foreground process group, and stdin is /dev/null: qemu -nographic (and the
# terminal devices of mach-v) access the terminal, which stops a background
# process (SIGTTOU/SIGTTIN) until the timeout expires.
run_limited() {
    timeout --foreground "$BENCH_TIMEOUT" "$@" </dev/null
}

BENCH_SRC_DIR="$PROGRAMS_DIR/src/embench-iot/embench-iot/src"

# Defaults
TARGETS=""
OUT_FILE="$PROJECT_ROOT_DIR/bench-results.txt"
RUNS_QEMU="${RUNS_QEMU:-3}"
RUNS_MACHV="${RUNS_MACHV:-3}"

usage() {
    cat <<EOF
Usage: scripts/bench.sh [options]

Runs every embench-iot benchmark under the available emulators and writes a
MIPS comparison to $OUT_FILE (also printed to stdout).

Emulators:
  mach-v            The libgccjit JIT emulator (reports both raw MIPS and the
                   higher SIM MIPS, where SIM MIPS excludes block compilation
                   and is measured with MACHV_SYNC_COMPILE=1
                   MACHV_COMPILE_THRESHOLD=1).
  mach-v-interp     The mach-v interpreter build.
  qemu             qemu-system-riscv32 'virt' (TCG). MIPS = guest instructions /
                   wall time.

Environment: QEMU (binary), RUNS_QEMU, RUNS_MACHV, BENCH_TIMEOUT (seconds per
run, default 300; a run that times out is reported as failed).

Options:
  --targets <b1 ...>  Run only the listed benchmarks (default: all).
  --out <file>        Result file (default: $OUT_FILE).
  --runs <n>          QEMU timing runs per benchmark (default: $RUNS_QEMU).
  --runs-machv <n>     mach-v / mach-v-interpreter runs per benchmark, with the
                      MIPS reported being the median across runs
                      (default: $RUNS_MACHV).
  -h, --help          Show this help.

The emulator and the embench-iot programs are built on demand via
scripts/tvbuild.sh and scripts/pbuild.sh; build the QEMU target layout with
scripts/pbuild.sh --qemu.
EOF
}

# --- Build helpers ----------------------------------------------------------

ensure_emulator() {
    if [[ ! -x "$EXE_MACHV" || ! -x "$EXE_INT" ]]; then
        echo ">> Building emulator (mach-v / mach-v-interpreted)"
        bash "$SCRIPTS_DIR/tvbuild.sh"
    fi
}

ensure_programs() {
    if [[ ! -d "$EMBENCH_MACHV_DIR" ]]; then
        echo ">> Building embench-iot (mach-v)"
        bash "$SCRIPTS_DIR/pbuild.sh"
    fi
    if [[ ! -d "$EMBENCH_QEMU_DIR" ]]; then
        echo ">> Building embench-iot (qemu)"
        bash "$SCRIPTS_DIR/pbuild.sh" --qemu
    fi
}

# QEMU -cpu for the architecture the QEMU benchmarks were built for
# (RISCV_ARCH of programs/build-qemu). QEMU's default rv32 CPU has no vector
# extension: vector instructions trap as illegal, and the guest's trap handler
# returns to the same instruction forever.
qemu_cpu() {
    local cache="$PROGRAMS_DIR/build-qemu/CMakeCache.txt"
    local arch cpu="rv32"
    arch="$(sed -n 's/^RISCV_ARCH:[A-Z]*=//p' "$cache" 2>/dev/null | tr '[:upper:]' '[:lower:]')"
    if [[ "$arch" =~ _zve32x(_|$) ]]; then
        cpu+=",zve32x=true"
    elif [[ "$arch" =~ _zve32f(_|$) ]]; then
        cpu+=",zve32f=true"
    elif [[ "$arch" =~ ^rv32[a-z]*v ]]; then
        cpu+=",v=true"
    fi
    if [[ "$arch" =~ _zvl([0-9]+)b ]]; then
        cpu+=",vlen=${BASH_REMATCH[1]}"
    fi
    echo "$cpu"
}

# --- Benchmark names --------------------------------------------------------

get_benchmarks() {
    if [[ -n "${TARGETS}" ]]; then
        printf '%s\n' ${TARGETS}
        return
    fi
    local d
    for d in "$BENCH_SRC_DIR"/*; do
        [[ -d "$d" ]] || continue
        basename "$d"
    done | sort
}

# --- Measurement helpers ----------------------------------------------------

# Print the median of the given numeric values, or "NA" if none are numeric.
median_of() {
    local x nums=()
    for x in "$@"; do
        [[ "$x" =~ ^[0-9.]+$ ]] && nums+=("$x")
    done
    if [[ ${#nums[@]} -eq 0 ]]; then
        echo "NA"
        return
    fi
    printf '%s\n' "${nums[@]}" | sort -n | awk -v n="${#nums[@]}" \
        'NR==int((n+1)/2){printf "%.2f", $1}'
}

# Parse mach-v (JIT) output over RUNS_MACHV runs: instruction count + the medians
# of raw MIPS and SIM MIPS. Sets globals: INSTR, RAW_MIPS, SIM_MIPS.
#
# Raw MIPS are measured in the default mode (tiered, background compilation).
# There, no compilation happens on the execution thread, so SIM MIPS would just
# equal raw MIPS. SIM MIPS are therefore measured in a separate run that
# compiles every re-entered block synchronously, which reflects the quality of
# the generated code.
parse_machv() {
    local out i mips sim instr
    local -a raws=() sims=()
    for ((i=0;i<RUNS_MACHV;i++)); do
        out="$(run_limited "$EXE_MACHV" "$1" 2>&1)"
        instr="$(echo "$out" | grep -oE '[0-9]+ instructions' | grep -oE '[0-9]+' | head -1)"
        mips="$(echo "$out" | grep -E '^\s*\[Main\] [0-9.]+ MIPS$' | grep -oE '[0-9.]+' | head -1)"
        [[ -n "$instr" ]] && INSTR="$instr"
        [[ -n "$mips" ]] && raws+=("$mips")

        # out="$(MACHV_SYNC_COMPILE=1 MACHV_COMPILE_THRESHOLD=1 run_limited "$EXE_MACHV" "$1" 2>&1)"
        out="$(MACHV_COMPILE_THRESHOLD=1000 run_limited "$EXE_MACHV" "$1" 2>&1)"
        sim="$(echo "$out" | grep -E '^\s*\[Main\] [0-9.]+ SIM MIPS$' | grep -oE '[0-9.]+' | head -1)"
        [[ -n "$sim" ]] && sims+=("$sim")
    done
    RAW_MIPS="$(median_of "${raws[@]}")"
    SIM_MIPS="$(median_of "${sims[@]}")"
}

# Run mach-v-interpreted over RUNS_MACHV runs; sets INT_MIPS to the median
# (raw == sim for the interpreter).
parse_interp() {
    local out i mips
    local -a vals=()
    for ((i=0;i<RUNS_MACHV;i++)); do
        out="$(run_limited "$EXE_INT" "$1" 2>&1)"
        mips="$(echo "$out" | grep -E '^\s*\[Main\] [0-9.]+ MIPS$' | grep -oE '[0-9.]+' | head -1)"
        [[ -n "$mips" ]] && vals+=("$mips")
    done
    INT_MIPS="$(median_of "${vals[@]}")"
}

# Median wall-clock time (seconds) over n invocations of "$@".
# Prints the median time, or "FAIL" if any invocation exited non-zero (which
# would make the measured time meaningless, e.g. a benchmark crash).
measure_median() {
    local n="$1"; shift
    local times=() i s e anyfail=0
    for ((i=0;i<n;i++)); do
        s=$(date +%s.%N)
        run_limited "$@" >/dev/null 2>&1 || anyfail=1
        e=$(date +%s.%N)
        times+=("$(echo "$e - $s" | bc -l)")
    done
    if [[ "$anyfail" -eq 1 || ${#times[@]} -eq 0 ]]; then
        echo "FAIL"
        return 1
    fi
    printf '%s\n' "${times[@]}" | sort -n | awk -v n="${#times[@]}" \
        'NR==int((n+1)/2){printf "%.9f", $1}'
}

# MIPS = guest instructions / millions of seconds of wall time.
compute_mips() {
    local instr="$1" time_s="$2"
    if [[ -n "$instr" && "$instr" -gt 0 && -n "$time_s" && "$time_s" != "FAIL" ]]; then
        awk -v i="$instr" -v t="$time_s" \
            'BEGIN{if(t>0) printf "%.2f", i/(t*1000000); else printf "NA"}'
    else
        printf "NA"
    fi
}

# --- Run all benchmarks ------------------------------------------------------

run_benchmarks() {
    local bench bin_machv bin_qemu
    local t_qemu mips_qemu
    # These are set by parse_machv/parse_interp (bash dynamic scoping).
    local INSTR RAW_MIPS SIM_MIPS INT_MIPS
    local cpu
    cpu="$(qemu_cpu)"

    {
        echo "# embench-iot benchmark comparison"
        echo "# host: $(uname -srm)"
        echo "# qemu: $("$QEMU" --version | head -1), -cpu $cpu"
        echo "# mach-v raw MIPS = guest instructions / total wall time (default mode)"
        echo "# mach-v SIM MIPS = guest instructions / (wall time - block compilation time),"
        echo "#                   with synchronous compilation of every re-entered block"
        echo "# qemu MIPS      = guest instructions / qemu wall time (instructions from mach-v)"
        echo
        printf "%-16s %10s %10s %10s %10s %12s\n" \
            "benchmark" "machv_raw" "machv_sim" "machv_int" "qemu" "instr"
    }

    for bench in $(get_benchmarks); do
        bin_machv="$EMBENCH_MACHV_DIR/$bench"
        bin_qemu="$EMBENCH_QEMU_DIR/$bench"

        if [[ ! -x "$bin_machv" ]]; then
            echo "Warn: mach-v benchmark '$bench' missing at $bin_machv, skipping" >&2
            continue
        fi

        # mach-v (JIT): instruction count + raw + SIM MIPS
        parse_machv "$bin_machv"

        # mach-v-interpreted
        parse_interp "$bin_machv"

        # qemu
        t_qemu="$(measure_median "$RUNS_QEMU" "$QEMU" $QEMU_CONF -cpu "$cpu" -kernel "$bin_qemu")"
        mips_qemu="$(compute_mips "$INSTR" "$t_qemu")"

        printf "%-16s %10s %10s %10s %10s %12s\n" \
            "$bench" \
            "$RAW_MIPS" "$SIM_MIPS" "$INT_MIPS" \
            "$mips_qemu" "$INSTR"
    done
}

# --- Argument parsing --------------------------------------------------------

DO_TARGETS=0
while [[ $# -gt 0 ]]; do
    case $1 in
        --targets)
            # Consume the following non-option tokens as benchmark names
            DO_TARGETS=1
            shift
            ;;
        --out)
            OUT_FILE="$2"
            shift
            shift
            ;;
        --runs)
            RUNS_QEMU="$2"
            shift
            shift
            ;;
        --runs-machv)
            RUNS_MACHV="$2"
            shift
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        -*)
            >&2 echo "Unknown option $1"
            usage
            exit 1
            ;;
        *)
            if [[ "$DO_TARGETS" -eq 1 ]]; then
                TARGETS="${TARGETS}${TARGETS:+ }$1"
                shift
            else
                >&2 echo "Unexpected argument $1"
                usage
                exit 1
            fi
            ;;
    esac
done

ensure_emulator
ensure_programs

run_benchmarks | tee "$OUT_FILE"

echo
echo ">> Results written to $OUT_FILE"
