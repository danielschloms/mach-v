#!/usr/bin/env python3
"""
Generates src/decoder/instructions_v.cpp, the RISC-V V extension, which is
executed by softvector.

For every V instruction of instr_dict_rv32.json (see gen-encoding.sh; V is the
same in instr_dict_rv64.json) this generates
  - v_<insn>(CPU *, operands...): the inner function, which executes the
    instruction. Arithmetic instructions call the softvector function of the
    same (or a mapped) name, whose arguments are derived from the softvector
    prototype (parameter names), see sv_argument(). Loads and stores are derived
    from the instruction name and call the helpers of instructions_v_common.hpp.
  - insn_<insn>(CPU &, Translator &, operands...): executes v_<insn> and translates
    it into a call of v_<insn>, see vext::exec_v.

The softvector prototypes are read from softvector.h, expanded by the C++
preprocessor.

Usage: gen-instructions-v.py [--dict PATH] [--softvector-header PATH]
                             [--out PATH] [--cxx COMPILER] [--no-format]
"""

import argparse
import datetime
import json
import pathlib
import re
import shutil
import subprocess

SCRIPT_DIR = pathlib.Path(__file__).parent
ROOT_DIR = SCRIPT_DIR.parent.parent
UTC_NOW = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M:%S UTC")

# Instructions whose softvector function has a different name
RENAMES = {
    "vmadc_vvm": "vmadc_vv",
    "vmadc_vxm": "vmadc_vx",
    "vmadc_vim": "vmadc_vi",
    "vmsbc_vvm": "vmsbc_vv",
    "vmsbc_vxm": "vmsbc_vx",
    "vmerge_vvm": "vmerge_vv",
    "vmerge_vxm": "vmerge_vx",
    "vmerge_vim": "vmerge_vi",
    "vmv_v_v": "vmv_vv",
    "vmv_v_x": "vmv_vx",
    "vmv_v_i": "vmv_vi",
    "vmv_s_x": "vmv_sx",
    "vmv_x_s": "vmv_xs",
    "vwadd_wv": "vwadd_w_vv",
    "vwadd_wx": "vwadd_w_vx",
    "vwaddu_wv": "vwaddu_w_vv",
    "vwaddu_wx": "vwaddu_w_vx",
    "vwsub_wv": "vwsub_w_vv",
    "vwsub_wx": "vwsub_w_vx",
    "vwsubu_wv": "vwsubu_w_vv",
    "vwsubu_wx": "vwsubu_w_vx",
}

# Integer extension: vs1 field of the encoding, as softvector expects it
EXTENSIONS = {
    "vzext_vf8": 0b00010,
    "vsext_vf8": 0b00011,
    "vzext_vf4": 0b00100,
    "vsext_vf4": 0b00101,
    "vzext_vf2": 0b00110,
    "vsext_vf2": 0b00111,
}

# Fixed-point instructions that saturate (set vxsat)
SATURATING = re.compile(r"^(vsaddu?|vssubu?|vsmul|vnclipu?)_")

# Whole register moves, vmv<nr>r.v (softvector: imm = nr - 1)
WHOLE_MOVE = re.compile(r"^vmv(\d)r_v$")

# Loads & stores
UNIT = re.compile(r"^v([ls])(?:seg(\d))?e(\d+)(ff)?_v$")
STRIDED = re.compile(r"^v([ls])s(?:seg(\d))?e(\d+)_v$")
INDEXED = re.compile(r"^v([ls])[ou]x(?:seg(\d))?ei(\d+)_v$")
WHOLE_LOAD = re.compile(r"^vl(\d)re(\d+)_v$")
WHOLE_STORE = re.compile(r"^vs(\d)r_v$")
MASK = re.compile(r"^v([ls])m_v$")

# Order of the operands in the assembly (PRINT_ASM)
ASM_ORDER = ["rd", "vd", "vs3", "vs2", "vs1", "rs1", "rs2", "simm5", "zimm5", "zimm11", "zimm10", "vm"]


def read_prototypes(header: pathlib.Path, cxx: str) -> dict[str, list[str]]:
    """Parameter names of all functions of softvector.h"""
    expanded = subprocess.run(
        [cxx, "-E", "-P", "-x", "c++", str(header)],
        capture_output=True,
        text=True,
        check=True,
    ).stdout
    prototypes = {}
    for match in re.finditer(r"\w+\s+(\w+)\s*\(([^;{]*?)\)\s*;", expanded):
        name, params = match.groups()
        prototypes[name] = [
            re.sub(r"\s+", " ", param.strip()).split(" ")[-1].lstrip("*")
            for param in params.split(",")
        ]
    return prototypes


# Operands of the arithmetic instructions (vector_constraints.hpp), first match.
# Not listed: vadd.vv etc. (single)
CONSTRAINTS = [
    (r"^vf?wred\w+_vs$", "widening_reduction"),
    (r"^vf?red\w+_vs$", "reduction"),
    (r"^vf?w\w+_w[vxf]$", "widening_wide"),
    (r"^vf?w", "widening"),
    (r"^vf?n\w+_w[vxi]?$", "narrowing"),
    (r"^vf?mv_(x_s|s_x|f_s|s_f)$", "scalar_move"),
    (r"^vms[bio]f_m$", "mask_set"),
    (r"^(vms|vmf|vmadc)", "compare"),
    (r"^viota_m$", "iota"),
    (r"^vcompress_vm$", "compress"),
    (r"^vrgatherei16_vv$", "gather_16"),
    (r"^(vrgather|vslideup|vf?slide1up)_", "no_overlap"),
]
EXTENSION = re.compile(r"^v[zs]ext_vf(\d)$")

# Instructions on masks, which have no constraints
MASK_LOGICAL = re.compile(r"^(vm\w+_mm|vcpop_m|vfirst_m)$")

# Instructions that are illegal if vstart is not 0: they can not be continued
NOT_RESTARTABLE = re.compile(r"^(vf?w?red\w+_vs|vcpop_m|vfirst_m|vms[bio]f_m|viota_m|vcompress_vm)$")


def is_fp(sv_name: str) -> bool:
    return sv_name.startswith(("vf", "vmf")) and sv_name != "vfirst_m"


def fp_scalar_insn(name: str) -> bool:
    """Instructions whose rs1 (or rd) is a FP register"""
    return name.endswith(("_vf", "_vfm", "_wf")) or name in ("vfmv_s_f", "vfmv_v_f", "vfmv_f_s")


class Generated:
    def __init__(self, name: str, fields: list[str], body: list[str], result: str):
        self.name = name
        self.fields = fields
        self.body = body
        self.result = result


def sv_argument(param: str, name: str, sv_name: str, fields: list[str]) -> str:
    """C++ expression for the softvector parameter param"""
    if param == "vector_field":
        return "vext::field(cpu)"
    if param == "scalar_field":
        if fp_scalar_insn(name):
            return "vext::fregs(cpu)"
        return "vext::x_source(cpu, rs1)" if "rs1" in fields else "vext::xregs(cpu)"
    if param in ("float_scalar_field", "pF"):
        return "vext::fregs(cpu)"
    if param == "vtype":
        return "state.vtype"
    if param in ("masked_instruction_bit", "mask_bit"):
        if "vm" in fields:
            return "vm"
        # Carry-in / merge with v0 (vvm, vxm, vim, vfm) is encoded as vm = 0
        return "0" if re.search(r"_v[vxif]m$", name) else "1"
    if param in ("vd", "pRd"):
        return "rd" if "rd" in fields else "vd"
    if param in ("vs1", "vs2"):
        return param
    if param in ("rs1", "pRs1"):
        return "rs1"
    if param in ("imm", "pVimm"):
        if (match := WHOLE_MOVE.match(name)) is not None:
            return str(int(match.group(1)) - 1)
        return "simm5" if "simm5" in fields else "zimm5"
    if param == "extension_encoding":
        return str(EXTENSIONS[name])
    if param == "vstart":
        return "state.vstart"
    if param == "vlen":
        return "vlen"
    if param == "vl":
        # Whole register moves don't depend on vl
        return "UINT32_MAX" if WHOLE_MOVE.match(name) else "state.vl"
    if param == "xlen":
        return "machine::xlen"
    if param == "flen":
        return "vext::flen"
    if param in ("rounding_mode", "pRm"):
        return "vext::frm_of(cpu)" if is_fp(sv_name) else "vext::vxrm_of(cpu)"
    raise ValueError(f"{name}: unknown softvector parameter {param} of {sv_name}")


def gen_reserved(name: str, fields: list[str], fp: bool) -> str | None:
    """Condition for a reserved SEW or reserved registers"""
    if MASK_LOGICAL.match(name):
        return None
    if (match := WHOLE_MOVE.match(name)) is not None:
        return f"(vd | vs2) % {match.group(1)} != 0" if match.group(1) != "1" else None
    if (match := EXTENSION.match(name)) is not None:
        constraints = f"extension({int(match.group(1)).bit_length() - 1})"
    else:
        constraints = next((c for pattern, c in CONSTRAINTS if re.match(pattern, name)), "single") + "()"
    constraints = f"vector_constraints::{constraints}"
    if fp:
        constraints = f"vector_constraints::fp({constraints})"
    if constraints.endswith("::scalar_move()"):
        return None
    args = ["cpu->csrs[vtype]"]
    if "scalar_move" not in constraints:
        args += [sv_argument("mask_bit", name, name, fields), *(f for f in ("vd", "vs2", "vs1") if f in fields)]
    return f"!vector_constraints::is_legal<{constraints}>({', '.join(args)})"


def gen_arithmetic(name: str, fields: list[str], prototypes: dict) -> list[str]:
    if WHOLE_MOVE.match(name):
        sv_name = "vmvr_v"
    elif name in EXTENSIONS:
        sv_name = "vext_vf"
    else:
        sv_name = RENAMES.get(name, name)
    if sv_name not in prototypes:
        raise ValueError(f"{name}: no softvector function {sv_name}")
    params = prototypes[sv_name]
    args = ", ".join(sv_argument(param, name, sv_name, fields) for param in params)

    fp = is_fp(sv_name)
    illegal = ["!vext::legal(cpu)"]
    if fp:
        illegal.append("!vext::legal_frm(cpu)")
    if NOT_RESTARTABLE.match(name):
        illegal.append("cpu->csrs[vstart] != 0")
    if (reserved := gen_reserved(name, fields, fp)) is not None:
        illegal.append(reserved)
    body = [f"if ({' || '.join(illegal)}) {{", "  return vext::Outcome::IllegalInstruction;", "}"]
    body.append("[[maybe_unused]] auto const state = vext::state(cpu);")
    saturating = SATURATING.match(name) is not None
    if fp:
        body.append("vext::begin_fp();")
    call = f"::{sv_name}({args});"
    body.append(f"auto const saturated = {call}" if saturating else call)
    if saturating:
        body.append("vext::saturate(cpu, saturated);")
    if fp:
        body.append("vext::end_fp(cpu);")
    if "pRd" in params and not fp_scalar_insn(name):
        body.append("vext::end_x_result(cpu, rd);")
    body.append("vext::finish(cpu);")
    body.append("return vext::Outcome::Completed;")
    return body


def gen_memory(name: str, fields: list[str]) -> list[str] | None:
    load = "VLSU::Direction::Load"
    store = "VLSU::Direction::Store"
    reg = "vs3" if "vs3" in fields else "vd"
    vm = "vm" if "vm" in fields else "1"
    if (m := UNIT.match(name)) is not None:
        direction, nf, eew, ff = m.groups()
        nf = nf or "1"
        if ff:
            return [f"return vext::load_fault_first<{eew}, {nf}>(cpu, {reg}, rs1, {vm});"]
        d = load if direction == "l" else store
        return [f"return vext::access_strided<{d}, {eew}, {nf}>(cpu, {reg}, rs1, 0, true, {vm});"]
    if (m := STRIDED.match(name)) is not None:
        direction, nf, eew = m.groups()
        d = load if direction == "l" else store
        stride = "static_cast<int64_t>(static_cast<signed_reg_t>(cpu->read_reg(rs2)))"
        return [f"return vext::access_strided<{d}, {eew}, {nf or '1'}>(cpu, {reg}, rs1, {stride}, false, {vm});"]
    if (m := INDEXED.match(name)) is not None:
        direction, nf, eew = m.groups()
        d = load if direction == "l" else store
        return [f"return vext::access_indexed<{d}, {eew}, {nf or '1'}>(cpu, {reg}, rs1, vs2, {vm});"]
    if (m := WHOLE_LOAD.match(name)) is not None:
        nr, eew = m.groups()
        return [f"return vext::access_whole<{load}>(cpu, {reg}, rs1, {nr}, {eew});"]
    if (m := WHOLE_STORE.match(name)) is not None:
        return [f"return vext::access_whole<{store}>(cpu, {reg}, rs1, {m.group(1)}, 8);"]
    if (m := MASK.match(name)) is not None:
        d = load if m.group(1) == "l" else store
        return [f"return vext::access_mask<{d}>(cpu, {reg}, rs1);"]
    return None


def gen_vsetvl(name: str) -> list[str] | None:
    keep = "rd == zero && rs1 == zero"
    avl = "rs1 != zero ? cpu->read_reg(rs1) : ~reg_t{0}"
    if name == "vsetvli":
        return [f"vext::set_vl(cpu, rd, zimm11, {avl}, {keep});"]
    if name == "vsetivli":
        return ["vext::set_vl(cpu, rd, zimm10, zimm5, false);"]
    if name == "vsetvl":
        return [f"vext::set_vl(cpu, rd, cpu->read_reg(rs2), {avl}, {keep});"]
    return None


def asm_kind(field: str, name: str) -> str:
    """Operand kind for vext::asm_operand"""
    if field in ("vd", "vs1", "vs2", "vs3"):
        return "v"
    if field == "vm":
        return "m"
    if field == "rd":
        return "f" if name == "vfmv_f_s" else "x"
    if field == "rs1":
        return "f" if fp_scalar_insn(name) and name != "vfmv_f_s" else "x"
    if field == "rs2":
        return "x"
    return "i"


def used_registers(gen: Generated) -> str:
    """The x and f registers an instruction accesses, as GuestRegisters"""
    used = []
    for field in ("rs1", "rs2", "rd"):
        if field in gen.fields:
            reg = "FReg" if asm_kind(field, gen.name) == "f" else "XReg"
            used.append(f"{'writes' if field == 'rd' else 'reads'}({reg}{{{field}}})")
    return " | ".join(used) or "no_registers"


def gen_insn(gen: Generated) -> str:
    params = "".join(f", [[maybe_unused]] reg_t const {f}" for f in gen.fields)
    inner = f"auto v_{gen.name}(CPU *cpu{params}) -> {gen.result} {{\n"
    inner += "".join(f"  {line}\n" for line in gen.body)
    inner += "}\n\n"

    insn_params = "".join(f", reg_t const {f}" for f in gen.fields)
    args = "".join(f", {f}" for f in gen.fields)
    mnemonic = gen.name.replace("_", ".")
    ordered = [f for f in ASM_ORDER if f in gen.fields]
    asm_args = "".join(f", vext::asm_operand('{asm_kind(f, gen.name)}', {f})" for f in ordered)
    asm_fmt = " ".join("{}" for _ in ordered)
    insn = f"auto insn_{gen.name}(CPU &cpu, Translator &jit{insn_params}) -> void {{\n"
    insn += "#ifdef PRINT_ASM\n"
    insn += f'  cpu.asm_string += std::format("    {mnemonic} {asm_fmt}"{asm_args});\n'
    insn += "#endif\n"
    insn += f'  vext::exec_v<&v_{gen.name}>(cpu, jit, "{gen.name}", {used_registers(gen)}{args});\n'
    insn += "}\n\n"
    return inner, insn


def operand_fields(varfields: list[str]) -> list[str]:
    # Same as gen-decoder.py, V instructions have no split immediates
    assert not any(f.endswith(("hi", "lo")) for f in varfields)
    return list(varfields)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--dict", type=pathlib.Path, default=SCRIPT_DIR / "instr_dict_rv32.json")
    parser.add_argument(
        "--softvector-header",
        type=pathlib.Path,
        default=ROOT_DIR / "mach-v" / "thirdparty" / "softvector" / "include" / "target" / "riscv" / "softvector.h",
    )
    parser.add_argument("--out", type=pathlib.Path, default=ROOT_DIR / "mach-v" / "src" / "decoder" / "instructions_v.cpp")
    parser.add_argument("--cxx", default=shutil.which("clang++") or "c++")
    parser.add_argument("--no-format", action="store_true", help="Don't run clang-format")
    args = parser.parse_args()

    with open(args.dict, "r", encoding="utf-8") as file:
        instr_dict = json.load(file)
    prototypes = read_prototypes(args.softvector_header, args.cxx)

    generated = []
    for name in sorted(instr_dict):
        info = instr_dict[name]
        if info["extension"][0] != "rv_v":
            continue
        fields = operand_fields(info["variable_fields"])
        body = gen_memory(name, fields) or gen_vsetvl(name) or gen_arithmetic(name, fields, prototypes)
        # vsetvl has no exceptions
        result = "void" if name.startswith("vset") else "vext::Outcome"
        generated.append(Generated(name, fields, body, result))

    out = [
        "/**\n * @file\n * @author Daniel Schloms\n"
        " * @brief Semantics of the V extension instructions (insn_<name>), mostly calls\n"
        " * into softvector.\n */\n\n",
        f"// AUTO-GENERATED by scripts/codegen/gen-instructions-v.py {UTC_NOW}\n",
        f"// {len(generated)} instructions\n\n",
        '#include "instructions_v_common.hpp"\n',
        '#include "vector_constraints.hpp"\n',
        "#include <architecture/riscv.hpp>\n",
        "#include <cpu/cpu.hpp>\n",
        "#include <cstdint>\n",
        "#include <decoder/instructions.hpp>\n",
        "#include <jit/translator.hpp>\n\n",
        "// NOLINTBEGIN(readability-function-cognitive-complexity)\n\n",
        "namespace {\n\n",
    ]
    inners, insns = zip(*(gen_insn(gen) for gen in generated))
    out += inners
    out += ["} // namespace\n\n"]
    out += insns
    out += ["// NOLINTEND(readability-function-cognitive-complexity)\n"]
    content = "".join(out)

    if not args.no_format and (clang_format := shutil.which("clang-format")) is not None:
        content = subprocess.run(
            [clang_format, f"--assume-filename={args.out}"],
            input=content,
            capture_output=True,
            text=True,
            check=True,
            cwd=ROOT_DIR,
        ).stdout
    args.out.write_text(content, encoding="utf-8")
    print(f"Wrote {args.out} ({len(generated)} instructions)")


if __name__ == "__main__":
    main()
