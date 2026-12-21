#!/usr/bin/env python3
"""Interleaved A/B benchmark of two simulator binaries on embench-iot.

The host is often loaded and code placement alone moves results by a few
percent, so the binaries are run alternately (old/new, then new/old in the
next round) and judged on `perf stat` counts: cycles (all threads, so the
DBT's background compilation counts), instructions, branch misses and, where
the CPU has the event, indirect branch mispredictions (ROADMAP section 0).

Usage:
  cp build/src/mach-v /tmp/old              # before the change
  ... change, cmake --build build ...
  scripts/regression/ab-bench.py /tmp/old build/src/mach-v                 # 20x, 5 rounds
  scripts/regression/ab-bench.py --scale 1000 --rounds 3 /tmp/old build/src/mach-v
  scripts/regression/ab-bench.py --programs crc32,wikisort --sim-args="-t 10000" A B
  scripts/regression/ab-bench.py build/src/mach-v build/src/mach-v      # A/A: the noise

Scaled embench programs (GLOBAL_SCALE_FACTOR) are built on demand into
programs/<build>-scale<N>, with the toolchain settings of programs/<build>.
Per program it prints the median cycles of old and new, the median and range
of the per-round ratios new/old (paired, so a slow round affects both), and
the median ratio of the other events. The total line sums the medians.
Indirect mispredictions vary a lot between runs of the same binary (A/A runs
show the spread): judge them over many rounds or programs. Exit status: 0, or 2 if a
run fails.
"""

import argparse
import os
import pathlib
import re
import shutil
import statistics
import tempfile
import subprocess
import sys

ROOT_DIR = pathlib.Path(__file__).resolve().parent.parent.parent
PROGRAMS_DIR = ROOT_DIR / "programs"
BASE_EVENTS = ["cycles", "instructions", "branch-misses"]
# Indirect branch mispredictions (AMD Zen, Intel)
INDIRECT_EVENTS = ["ex_ret_brn_ind_misp", "br_misp_retired.indirect"]
CACHE_ENTRY = re.compile(r"^(\w+):\w+=(.*)$")


def fail(message: str) -> None:
    print(f"Error: {message}", file=sys.stderr)
    sys.exit(2)


def indirect_event() -> str | None:
    try:
        listing = subprocess.run(["perf", "list"], capture_output=True, text=True).stdout
    except OSError:
        fail("perf not found")
    for event in INDIRECT_EVENTS:
        if re.search(rf"^\s*{re.escape(event)}\b", listing, re.MULTILINE):
            return event
    return None


def scaled_programs(base: pathlib.Path, scale: int, names: list[str]) -> pathlib.Path:
    """The embench directory of the scaled build, built if needed"""
    if scale == 1:
        return base / "src" / "embench-iot"
    cache = base / "CMakeCache.txt"
    if not cache.is_file():
        fail(f"{base} is not configured (scripts/build/pbuild.sh first)")
    entries = {}
    for line in cache.read_text().splitlines():
        if match := CACHE_ENTRY.match(line):
            entries[match.group(1)] = match.group(2)
    build = base.with_name(f"{base.name}-scale{scale}")
    options = [f"-DEMBENCH_SCALE={scale}", "-DVECTOR_TESTS=OFF"]
    for key in ("RISCV_GCC_PREFIX", "RISCV_ARCH", "RISCV_ABI", "SIMULATOR_BUILD_DIR", "QEMU"):
        if key in entries:
            options.append(f"-D{key}={entries[key]}")
    steps = [
        ["cmake", "-S", str(PROGRAMS_DIR), "-B", str(build), *options],
        ["cmake", "--build", str(build), f"-j{os.cpu_count()}", "--target", *names],
    ]
    for step in steps:
        result = subprocess.run(step, capture_output=True, text=True)
        if result.returncode != 0:
            fail(f"building the scaled programs failed:\n{result.stdout[-3000:]}{result.stderr[-3000:]}")
    return build / "src" / "embench-iot"


def run(binary: str, sim_args: list[str], program: pathlib.Path, events: list[str], timeout: int):
    """Counts of one run (event -> value) and the elapsed seconds"""
    command = ["perf", "stat", "-x", ",", "-e", ",".join(f"{e}:u" for e in events),
               binary, *sim_args, str(program)]
    try:
        result = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        fail(f"{binary} {program.name}: timeout after {timeout} s")
    if result.returncode != 0:
        fail(f"{binary} {program.name}: exit code {result.returncode}\n{result.stdout[-2000:]}{result.stderr[-2000:]}")
    counts = {}
    for line in result.stderr.splitlines():
        fields = line.split(",")
        if len(fields) >= 3:
            event = fields[2].removesuffix(":u")
            if event in events:
                if not fields[0].replace(".", "").isdigit():
                    fail(f"perf could not count {event} ({fields[0]})")
                counts[event] = float(fields[0])
    missing = [e for e in events if e not in counts]
    if missing:
        fail(f"perf output lacks {missing}:\n{result.stderr[-2000:]}")
    return counts


def fmt(value: float) -> str:
    for unit, factor in (("G", 1e9), ("M", 1e6), ("k", 1e3)):
        if abs(value) >= factor:
            return f"{value / factor:.3f}{unit}"
    return f"{value:.0f}"


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("old", help="baseline binary (mach-v or mach-v-interpreted)")
    parser.add_argument("new", help="changed binary")
    parser.add_argument("--scale", type=int, default=20, help="embench GLOBAL_SCALE_FACTOR (default 20)")
    parser.add_argument("--rounds", type=int, default=5, help="runs of each binary per program (default 5)")
    parser.add_argument("--programs", metavar="NAME,...", help="comma-separated embench programs (default: all)")
    parser.add_argument("--build", default=None,
                        help="programs build directory to take the toolchain from "
                             "(default: build, or build-rv64 if 'rv64' is in the path of NEW)")
    parser.add_argument("--sim-args", default="", help="arguments for both binaries, e.g. \"-t 10000\"")
    parser.add_argument("--timeout", type=int, default=3600, help="seconds per run (default 3600)")
    args = parser.parse_args()

    if shutil.which("perf") is None:
        fail("perf not found")
    events = BASE_EVENTS + ([e] if (e := indirect_event()) else [])
    base = PROGRAMS_DIR / (args.build or ("build-rv64" if "rv64" in args.new else "build"))
    embench_src = PROGRAMS_DIR / "src" / "embench-iot" / "embench-iot" / "src"
    names = args.programs.split(",") if args.programs else sorted(p.name for p in embench_src.iterdir() if p.is_dir())
    programs_dir = scaled_programs(base, args.scale, names)
    sim_args = args.sim_args.split()

    work = pathlib.Path(tempfile.mkdtemp(prefix="ab-bench-"))
    try:
        return compare(args, events, names, programs_dir, sim_args, work)
    finally:
        shutil.rmtree(work, ignore_errors=True)


def fresh_copy(source: str, work: pathlib.Path) -> str:
    """A new copy of @a source for one run, always at the same path.

    The same path: argv[0] and the environment are at the top of the stack,
    so a path of another length shifts the stack alignment of the whole run
    (several percent on identical binaries). A new copy: a file keeps its page
    cache pages (their physical placement, maybe huge pages) as long as it
    exists, which made one copy of a binary 26% slower than another copy of
    the same bytes, in every round. With a new copy per run this is noise
    that both sides share."""
    target = work / "bin" / "mach-v"
    target.parent.mkdir(exist_ok=True)
    target.unlink(missing_ok=True)
    shutil.copy2(source, target)
    return str(target)


def compare(args, events, names, programs_dir, sim_args, work: pathlib.Path) -> int:

    print(f"old: {args.old}\nnew: {args.new}")
    print(f"embench x{args.scale} from {programs_dir}, {args.rounds} rounds, args: {args.sim_args or '-'}\n")
    others = events[1:]
    short = {"instructions": "instr", "branch-misses": "br-miss"}
    header = (f"{'program':<16}{'cycles old':>11}{'new':>11}{'ratio':>8}{'[min, max]':>17}"
              + "".join(f"{short.get(e, 'ind-misp'):>10}" for e in others))
    print(header)

    totals = {e: [0.0, 0.0] for e in events}
    for name in names:
        program = programs_dir / name
        if not program.is_file():
            fail(f"{program} does not exist")
        results = {"old": [], "new": []}
        for round_ in range(args.rounds):
            order = ("old", "new") if round_ % 2 == 0 else ("new", "old")
            for side in order:
                binary = fresh_copy(args.old if side == "old" else args.new, work)
                results[side].append(run(binary, sim_args, program, events, args.timeout))
        ratio = {}
        for event in events:
            old = [r[event] for r in results["old"]]
            new = [r[event] for r in results["new"]]
            totals[event][0] += statistics.median(old)
            totals[event][1] += statistics.median(new)
            ratio[event] = [n / o for o, n in zip(old, new) if o > 0]
        cycles = ratio["cycles"]
        line = (f"{name:<16}{fmt(statistics.median(r['cycles'] for r in results['old'])):>11}"
                f"{fmt(statistics.median(r['cycles'] for r in results['new'])):>11}"
                f"{statistics.median(cycles):>8.3f}{f'[{min(cycles):.3f}, {max(cycles):.3f}]':>17}")
        for event in others:
            line += f"{statistics.median(ratio[event]):>10.3f}" if ratio[event] else f"{'-':>10}"
        print(line, flush=True)

    old, new = totals["cycles"]
    line = f"{'total':<16}{fmt(old):>11}{fmt(new):>11}{new / old:>8.3f}{'':>17}"
    for event in others:
        old, new = totals[event]
        line += f"{new / old:>10.3f}" if old > 0 else f"{'-':>10}"
    print(line)
    print("\nratio: median of the per-round ratios new/old; total: ratio of the summed medians")
    return 0


if __name__ == "__main__":
    sys.exit(main())
