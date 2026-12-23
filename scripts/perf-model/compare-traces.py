#!/usr/bin/env python3
"""Compare Mach-V performance model timing traces with reference traces.

A timing trace (CSV) has a header with the primary stages of the model and one
row per executed instruction with the timing variables after it (Mach-V:
CMake option PERF_TRACE, environment variable MACHV_PERF_TRACE; the ETISS
performance estimator writes the same format).

Usage:
  compare-traces.py <machv.csv> <reference.csv> [--asm <reference asm trace>]
  compare-traces.py --run "<simulator> [options]" --elf-dir <dir> --ref-dir <dir> [targets]

The second form runs the simulator (with its options, e.g. "mach-v -t 1") on
<elf-dir>/<target>_etiss for every
<ref-dir>/<target>_etiss_timing.csv (or the given targets), and compares the
traces. --asm / <ref-dir>/<target>_etiss_trace.txt is printed around the first
mismatch.
"""

import argparse
import csv
import os
import pathlib
import shlex
import subprocess
import sys
import tempfile


def read_csv(path):
    with open(path, newline="", encoding="utf-8") as f:
        rows = list(csv.reader(f))
    # Traces combined from rotated files repeat the header
    return rows[0], [[int(v) for v in r] for r in rows[1:] if r and r != rows[0]]


def compare(machv_path, ref_path, asm_path=None, context=3, quiet=False):
    """Returns (ok, summary)."""
    m_head, m_rows = read_csv(machv_path)
    r_head, r_rows = read_csv(ref_path)
    common = [c for c in r_head if c in m_head]
    missing = [c for c in r_head if c not in m_head]
    if missing:
        return False, f"columns missing in Mach-V trace: {missing}"
    m_idx = [m_head.index(c) for c in common]
    r_idx = [r_head.index(c) for c in common]

    def cycles(rows, idx):
        return max(max(r[i] for i in idx) for r in rows) if rows else 0

    n = min(len(m_rows), len(r_rows))
    first = None
    for row in range(n):
        if [m_rows[row][i] for i in m_idx] != [r_rows[row][i] for i in r_idx]:
            first = row
            break
    m_cycles, r_cycles = cycles(m_rows, m_idx), cycles(r_rows, r_idx)
    summary = (
        f"instructions {len(m_rows)} / {len(r_rows)}, cycles {m_cycles} / {r_cycles}"
        f" ({(m_cycles - r_cycles) / r_cycles * 100 if r_cycles else 0:+.3f} %)"
    )
    if first is None and len(m_rows) == len(r_rows):
        return True, summary
    if first is None:
        return False, summary + f", identical for the first {n} instructions"

    summary += f", first mismatch at instruction {first}"
    if not quiet:
        asm = []
        if asm_path is not None and os.path.exists(asm_path):
            with open(asm_path, encoding="utf-8") as f:
                asm = [l.split(";")[1].split("[")[0].strip() if ";" in l else l.strip() for l in f]
        print(f"  {'#':>7}  {'instruction':40s} stage: machv / reference")
        for row in range(max(0, first - context), min(n, first + context + 1)):
            diffs = [
                f"{c}: {m_rows[row][mi]}/{r_rows[row][ri]}"
                for c, mi, ri in zip(common, m_idx, r_idx)
                if m_rows[row][mi] != r_rows[row][ri]
            ]
            mark = ">" if row == first else " "
            # The ETISS timing trace has one row more than its assembly
            # trace (an initial row), so row i belongs to instruction i - 1
            offset = len(r_rows) - len(asm) if asm else 0
            text = asm[row - offset] if 0 <= row - offset < len(asm) else ""
            print(f"{mark} {row:>7}  {text[:40]:40s} {', '.join(diffs) if diffs else 'ok'}")
    return False, summary


def run_target(simulator, elf, trace_path):
    env = dict(os.environ, MACHV_PERF_TRACE=str(trace_path))
    result = subprocess.run([*shlex.split(simulator), str(elf)], env=env, capture_output=True, text=True, timeout=600)
    return result.returncode == 0 or trace_path.exists()


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("machv", nargs="?")
    parser.add_argument("reference", nargs="?")
    parser.add_argument("--asm")
    parser.add_argument("--run", help="simulator command to run (with PERF_TRACE), e.g. 'mach-v -t 1'")
    parser.add_argument("--elf-dir", type=pathlib.Path)
    parser.add_argument("--ref-dir", type=pathlib.Path)
    parser.add_argument("--details", action="store_true", help="print the first mismatch of every target")
    parser.add_argument("targets", nargs="*", default=[])
    args = parser.parse_args()

    if args.run is None:
        ok, summary = compare(args.machv, args.reference, args.asm)
        print(("OK " if ok else "MISMATCH ") + summary)
        return 0 if ok else 1

    targets = args.targets
    if args.machv:
        targets = [args.machv] + ([args.reference] if args.reference else []) + targets
    if not targets:
        targets = sorted(p.name[: -len("_etiss_timing.csv")] for p in args.ref_dir.glob("*_etiss_timing.csv"))
    n_ok = 0
    with tempfile.TemporaryDirectory() as tmp:
        for target in targets:
            elf = next(args.elf_dir.glob(f"*/{target}_etiss"), args.elf_dir / f"{target}_etiss")
            trace = pathlib.Path(tmp) / f"{target}.csv"
            if not elf.exists() or not run_target(args.run, elf, trace) or not trace.exists():
                print(f"{target:28s} ERROR (no ELF or no trace)")
                continue
            ok, summary = compare(
                trace,
                args.ref_dir / f"{target}_etiss_timing.csv",
                args.ref_dir / f"{target}_etiss_trace.txt",
                quiet=not args.details,
            )
            n_ok += ok
            print(f"{target:28s} {'OK      ' if ok else 'MISMATCH'} {summary}")
    print(f"{n_ok}/{len(targets)} identical")
    return 0 if n_ok == len(targets) else 1


if __name__ == "__main__":
    sys.exit(main())
