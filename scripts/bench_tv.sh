#!/usr/bin/env bash
# Benchmark helper: runs the simulator N times in a given mode and reports
# the average of the last MIPS / SIM MIPS lines.
# Usage: bench.sh [interpreted|jit] [runs]
set -euo pipefail

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$SCRIPTS_DIR")"
MODE="${1:-jit}"
RUNS="${2:-10}"
TARGET="${TARGET:-crc32}"

EXE="$PROJECT_ROOT_DIR/build/src/mach-v"
if [[ "$MODE" == "interpreted" ]]; then
  EXE="$EXE-interpreted"
fi
PROGRAM="$PROJECT_ROOT_DIR/programs/build/src/embench-iot/$TARGET"

mips_sum=0
simmips_sum=0
count=0
for ((i=0;i<RUNS;i++)); do
  out=$("$EXE" "$PROGRAM" 2>&1)
  mips=$(echo "$out"  | sed -n 's/.*\[Main\] \([0-9]*\.[0-9]*\) MIPS/\1/p')
  sim=$(echo "$out" | sed -n 's/.*\[Main\] \([0-9]*\.[0-9]*\) SIM MIPS/\1/p')
  if [[ -z "$mips" ]] || [[ -z "$sim" ]]; then
    echo "run $i: FAILED to parse. Output:"
    echo "$out" | tail -20
    continue
  fi
  mips_sum=$(echo "$mips_sum + $mips" | bc)
  simmips_sum=$(echo "$simmips_sum + $sim" | bc)
  count=$((count+1))
done

if [[ $count -eq 0 ]]; then
  echo "no valid runs"
  exit 1
fi
avg_mips=$(echo "scale=4; $mips_sum / $count" | bc)
avg_sim=$(echo "scale=4; $simmips_sum / $count" | bc)
echo "mode=$MODE runs=$count avg_MIPS=$avg_mips avg_SIM_MIPS=$avg_sim"
