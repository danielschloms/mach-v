#!/usr/bin/env python3
"""Compare the code the JIT generates in two versions of mach-v.

Runs a fixed set of guest programs with both binaries at `-s -t 1` (every
re-entered block is compiled) and MACHV_JIT_DUMP set, then compares the
dumped batches: libgccjit's C-like dump (`.c`, what the translator asked
for) and the assembly GCC made of it (`.s`, which also shows changed compile
options). For changes that should keep the translation as it is, identical
dumps are the proof (ROADMAP section 0).

Usage:
  cp build/src/mach-v /tmp/old         # before the change
  ... change, cmake --build build ...
  scripts/bench/diff-jit.py /tmp/old build/src/mach-v
  scripts/bench/diff-jit.py --show --programs crc32,xgboost /tmp/old build/src/mach-v

Host addresses (11 or more hex digits, 13 or more decimal digits) and
offsets between them (8 or more digits before a register) are normalized,
block function names are numbered in order of appearance, and each batch is
named by the guest PC of its first entry. Exit status: 0 if all dumps are
identical, 1 if any differ, 2 on errors, 3 if OLD is older than
MACHV_JIT_DUMP (no dumps).
"""

import argparse
import difflib
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT_DIR = pathlib.Path(__file__).resolve().parent.parent.parent

# Program name -> path in the programs build directory, per XLEN. Programs
# that loop (straight-line tests such as riscv-tests exit before anything is
# compiled): integer, F/D (xgboost; the default build is rv32gc) and, from
# the vector build (pbuild.sh --vector-tests), V. Missing ones are skipped.
PROGRAMS = {
    32: {
        "crc32": "build/src/embench-iot/crc32",
        "nettle-aes": "build/src/embench-iot/nettle-aes",
        "wikisort": "build/src/embench-iot/wikisort",
        "nsichneu": "build/src/embench-iot/nsichneu",
        "xgboost": "build/src/embench-iot/xgboost",
        "edn-rvv": "build-rvv/src/embench-iot/edn",
    },
    64: {
        "crc32": "build-rv64/src/embench-iot/crc32",
        "nettle-aes": "build-rv64/src/embench-iot/nettle-aes",
        "wikisort": "build-rv64/src/embench-iot/wikisort",
        "nsichneu": "build-rv64/src/embench-iot/nsichneu",
        "xgboost": "build-rv64/src/embench-iot/xgboost",
        "edn-rvv": "build-rvv-rv64/src/embench-iot/edn",
    },
}

HEX_ADDR = re.compile(r"\b0x[0-9a-f]{11,}\b")
DEC_ADDR = re.compile(r"(?<![\w.])-?\d{13,}\b")
# GCC addresses a host object relative to the address of another one, which
# differs in every run. Guest memory offsets have 7 digits at most (2 MiB).
ADDR_OFFSET = re.compile(r"(?<![\w.])-?\d{8,}(?=\(%r)")
BLOCK_NAME = re.compile(r"\bbfi?_\d+\b")
FIRST_PC = re.compile(r"case \(__uint\d+_t\)(\d+)")


def normalize(text: str) -> list[str]:
    text = HEX_ADDR.sub("ADDR", text)
    text = DEC_ADDR.sub("ADDR", text)
    text = ADDR_OFFSET.sub("OFFSET", text)
    names: dict[str, str] = {}

    def rename(match: re.Match) -> str:
        name = match.group(0)
        if name not in names:
            names[name] = f"{name.split('_')[0]}_#{len(names)}"
        return names[name]

    return BLOCK_NAME.sub(rename, text).splitlines()


def run(binary: str, program: pathlib.Path, dump_dir: pathlib.Path, args) -> tuple[int, str]:
    env = dict(os.environ, MACHV_JIT_DUMP=str(dump_dir))
    command = [binary, f"-O{args.opt}", "-s", "-t", str(args.threshold), str(program)]
    try:
        result = subprocess.run(
            command, env=env, capture_output=True, text=True, timeout=args.timeout
        )
    except subprocess.TimeoutExpired:
        return -1, f"timeout after {args.timeout} s"
    except OSError as error:
        sys.exit(f"Error: {binary}: {error}")
    return result.returncode, result.stdout + result.stderr


def load(dump_dir: pathlib.Path) -> dict[str, list[str]]:
    """Batches of one run: name '<first pc>-<n>.<c|s>' -> normalized lines"""
    batches: dict[str, list[str]] = {}
    seen: dict[str, int] = {}
    for c_file in sorted(dump_dir.glob("*.c")):
        text = c_file.read_text(errors="replace")
        match = FIRST_PC.search(text)
        pc = f"{int(match.group(1)):08x}" if match else "nopc"
        n = seen.get(pc, 0)
        seen[pc] = n + 1
        batches[f"{pc}-{n}.c"] = normalize(text)
        s_file = c_file.with_suffix(".s")
        if s_file.exists():
            batches[f"{pc}-{n}.s"] = normalize(s_file.read_text(errors="replace"))
    return batches


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("old", help="baseline mach-v binary")
    parser.add_argument("new", help="changed mach-v binary")
    parser.add_argument("--xlen", type=int, choices=(32, 64),
                        help="guest XLEN (default: 64 if 'rv64' is in the path of NEW)")
    parser.add_argument("--programs", metavar="NAME,...",
                        help="comma-separated names of the default set (default: all) or ELF paths")
    parser.add_argument("--programs-root", type=pathlib.Path, default=ROOT_DIR / "programs",
                        help="where the program paths of the default set start")
    parser.add_argument("-O", "--opt", type=int, default=2, help="JIT optimization level (default 2)")
    parser.add_argument("-t", "--threshold", type=int, default=1, help="compile threshold (default 1)")
    parser.add_argument("--timeout", type=int, default=600, help="seconds per run (default 600)")
    parser.add_argument("--keep", type=pathlib.Path, help="keep the raw dumps in this directory")
    parser.add_argument("--show", action="store_true", help="print a diff of every changed batch")
    parser.add_argument("--max-lines", type=int, default=200, help="diff lines per batch (--show)")
    args = parser.parse_args()

    xlen = args.xlen or (64 if "rv64" in args.new else 32)
    programs: dict[str, pathlib.Path] = {}
    for name in args.programs.split(",") if args.programs else PROGRAMS[xlen]:
        if name in PROGRAMS[xlen]:
            programs[name] = args.programs_root / PROGRAMS[xlen][name]
        elif pathlib.Path(name).is_file():
            programs[pathlib.Path(name).name] = pathlib.Path(name)
        else:
            sys.exit(f"Error: unknown program {name} (known: {', '.join(PROGRAMS[xlen])})")

    work = args.keep or pathlib.Path(tempfile.mkdtemp(prefix="diff-jit-"))
    status = 0
    dumped = {"old": False, "new": False}
    try:
        for name, program in programs.items():
            if not program.is_file():
                print(f"{name}: skipped, {program} does not exist")
                continue
            sides = {}
            for side, binary in (("old", args.old), ("new", args.new)):
                dump_dir = work / side / name
                shutil.rmtree(dump_dir, ignore_errors=True)
                dump_dir.mkdir(parents=True)
                code, output = run(binary, program, dump_dir, args)
                sides[side] = (code, output, load(dump_dir))
            (old_code, old_out, old), (new_code, new_out, new) = sides["old"], sides["new"]
            dumped["old"] |= bool(old)
            dumped["new"] |= bool(new)

            keys = sorted(old.keys() | new.keys())
            changed = [k for k in keys if k in old and k in new and old[k] != new[k]]
            only_old = [k for k in keys if k not in new]
            only_new = [k for k in keys if k not in old]
            same = len(keys) - len(changed) - len(only_old) - len(only_new)
            line = (f"{name}: {len(old) // 2} -> {len(new) // 2} batches, {same} files identical, "
                    f"{len(changed)} changed, {len(only_old)} only old, {len(only_new)} only new")
            if old_code != new_code:
                line += f"; exit code {old_code} -> {new_code}"
            print(line)
            if old_code != new_code or not old or changed or only_old or only_new:
                status = 1
            if not old and not new:
                print(f"  no batches dumped; output of new:\n{new_out[-2000:]}")
            if not old or not new:
                print(f"  only {'new' if new else 'old'} wrote dumps")
                continue
            listed = [(f"only {'old' if key in old else 'new'}", key) for key in only_old + only_new]
            listed += [("changed", key) for key in changed]
            for what, key in listed if args.show else listed[:20]:
                print(f"  {what}: {key}")
                if args.show and what == "changed":
                    diff = list(difflib.unified_diff(old[key], new[key], "old", "new", lineterm=""))
                    for diff_line in diff[: args.max_lines]:
                        print("    " + diff_line)
                    if len(diff) > args.max_lines:
                        print(f"    ... {len(diff) - args.max_lines} more lines (--max-lines)")
            if not args.show and len(listed) > 20:
                print(f"  ... {len(listed) - 20} more (--show lists all)")
        if dumped["new"] and not dumped["old"]:
            print("\nThe old binary wrote no dumps: it is older than MACHV_JIT_DUMP, not comparable")
            status = 3
    finally:
        if args.keep is None:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print(f"Dumps in {work}")
    return status


if __name__ == "__main__":
    sys.exit(main())
