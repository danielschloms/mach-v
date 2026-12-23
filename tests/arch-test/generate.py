#!/usr/bin/env python3
"""Builds the RISC-V architecture tests (riscv-arch-test, ACT4) for Mach-V.

Writes the configuration of one XLEN (config/ plus what depends on XLEN) and
runs the framework of riscv-arch-test, which computes the expected results with
Sail and puts them into self-checking ELFs: <output>/mach-v/elfs/. Only what
changed is built again.

Needs uv, sail_riscv_sim (get-sail.sh) and a RISC-V GCC.
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
CONFIG = HERE / "config"
ARCH_TEST = HERE / "riscv-arch-test"

# As in mach-v/include/machine/config.hpp and config/link.ld
MEMORY_SIZE = 0x200000


def sail_config(sail: str, xlen: int) -> str:
    """Sail's default configuration with the memory of Mach-V."""
    command = [sail, "--print-default-config", *(["--rv32"] if xlen == 32 else [])]
    text = subprocess.run(command, check=True, capture_output=True, text=True).stdout
    config = json.loads(re.sub(r"^\s*//.*$", "", text, flags=re.MULTILINE))

    # Sail's own devices stay where they are, outside of the memory
    boot_rom, devices, memory = config["memory"]["regions"]

    def place(region: dict, base: int, size: int) -> None:
        region["base"]["value"] = hex(base)
        region["size"]["value"] = hex(size)

    place(memory, 0, MEMORY_SIZE)
    # Sail writes its boot ROM and device tree here: not into the test
    place(boot_rom, MEMORY_SIZE, 0x1000)
    config["memory"]["dtb_address"]["value"] = hex(MEMORY_SIZE)
    config["memory"]["regions"] = [memory, boot_rom, devices]
    return json.dumps(config, indent=2)


def udb_config(xlen: int) -> str:
    text = (CONFIG / "udb.yaml").read_text()
    if xlen == 32:
        text = text.replace("params:\n", '  - { name: Zcf, version: "= 1.0.0" }\nparams:\n')
    return text + (
        f"  MXLEN: {xlen}\n"
        f"  MTVAL_WIDTH: {xlen}\n"
        f"  PHYS_ADDR_WIDTH: {32 if xlen == 32 else 56}\n"
        f"  HPM_COUNTER_EN: [{', '.join(['false'] * 32)}]\n"
        f"  MCOUNTENABLE_EN: [{', '.join(['false'] * 32)}]\n"
    )


def write(path: Path, text: str) -> None:
    """Leave an unchanged file alone, so that nothing is built again."""
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--xlen", type=int, choices=(32, 64), required=True)
    parser.add_argument("--output", type=Path, required=True, help="output directory")
    parser.add_argument("--suites", required=True, help="comma-separated, e.g. I,M,Zaamo")
    parser.add_argument("--gcc", default="riscv64-unknown-elf-gcc")
    parser.add_argument("--sail", default="sail_riscv_sim")
    parser.add_argument("--jobs", type=int, default=0, help="default: all CPUs")
    args = parser.parse_args()

    for tool, hint in (("uv", "https://docs.astral.sh/uv"), (args.gcc, "--gcc"), (args.sail, "tests/arch-test/get-sail.sh")):
        if shutil.which(tool) is None:
            print(f"Error: {tool} not found ({hint})", file=sys.stderr)
            return 1

    output = args.output.resolve()
    config = output / "config"
    config.mkdir(parents=True, exist_ok=True)
    for name in ("link.ld", "rvmodel_macros.h"):
        write(config / name, (CONFIG / name).read_text())
    write(config / "udb.yaml", udb_config(args.xlen))
    write(config / "sail.json", sail_config(args.sail, args.xlen))
    write(
        config / "test_config.yaml",
        "name: mach-v\n"
        f"compiler_exe: {shutil.which(args.gcc)}\n"
        f"ref_model_exe: {shutil.which(args.sail)}\n"
        "udb_config: udb.yaml\n"
        "linker_script: link.ld\n"
        "dut_include_dir: .\n"
        "include_priv_tests: False\n",
    )

    # The Python environment goes to the output directory, not into the submodule
    env = {**os.environ, "UV_PROJECT_ENVIRONMENT": str(output / "venv")}
    command = [
        *("uv", "run", "--quiet", "--frozen", "--no-dev", "--project", str(ARCH_TEST)),
        *("act", str(config / "test_config.yaml")),
        *("--workdir", str(output), "--test-dir", str(ARCH_TEST / "tests")),
        *("--coverpoint-dir", str(ARCH_TEST / "coverpoints")),
        *("--extensions", args.suites, "--jobs", str(args.jobs), "--keep-going"),
    ]
    return subprocess.run(command, env=env, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
