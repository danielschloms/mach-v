#!/usr/bin/env python3

import json
import pathlib
import datetime

SCRIPT_DIR = pathlib.Path(__file__).parent
ROOT_DIR = SCRIPT_DIR.parent
DECODER_SRC = ROOT_DIR / "src" / "decoder"
DECODER_INCL = ROOT_DIR / "include" / "decoder"
DECODER_PATH = DECODER_SRC / "treedecoder.cpp"
ONES = 0xFFFFFFFF
UTC_NOW = datetime.datetime.now(datetime.timezone.utc)

decoder_cpp = open(DECODER_PATH, "w", encoding="utf-8")
fun_dict = {}


def ctz(val: int) -> int:
    return (val & -val).bit_length() - 1


def clz(x: int, width: int = 32) -> int:
    return width - x.bit_length()


def compress_bits(value: int, mask: int) -> int:
    result = 0
    out_bit = 0

    for bit in range(mask.bit_length()):
        if mask & (1 << bit):
            result |= ((value >> bit) & 1) << out_bit
            out_bit += 1

    return result


def insn_compress_cpp(x: int) -> str:
    runs = []

    while x:
        # Skip zero bits.
        low = (x & -x).bit_length() - 1

        # Isolate the run starting at low.
        y = x >> low
        run_len = (~y & (y + 1)).bit_length() - 1

        high = low + run_len - 1
        runs.append((low, high))

        # Remove this run.
        x &= ~(((1 << run_len) - 1) << low)

    ex_str = ""
    compress_start = 0
    for run in runs:
        low, high = run
        width = high - low + 1
        if ex_str != "":
            if compress_start > 0:
                ex_str += f" | (extract_bits(insn, {low}, {width}) << {compress_start})"
            else:
                ex_str += f" | extract_bits(insn, {low}, {width})"
        else:
            if compress_start > 0:
                ex_str += f"(extract_bits(insn, {low}, {width}) << {compress_start})"
            else:
                ex_str += f"extract_bits(insn, {low}, {width})"
        compress_start += width

    return ex_str


class Node:
    def __init__(
        self,
        insns: list[str],
        relevant_bits: int,
        instr_dict: dict,
        group: int,
        parent_decider: int = 0,
    ):
        self.insns_ = insns
        self.parent_decider_ = parent_decider
        self.relevant_bits_ = relevant_bits
        self.decider_ = ONES & relevant_bits
        self.instr_dict_ = instr_dict
        self.children_: dict[int, Node] = {}
        self.decided_insns_ = []
        self.unique_groups_ = {}
        self.shift_ = 0
        self.group_ = group
        self._calc_decider()

    def _calc_decider(self):
        unique_masks = []
        for insn in self.insns_:
            mask = self.instr_dict_[insn]["mask_int"] & self.relevant_bits_
            if mask not in unique_masks:
                unique_masks.append(mask)

        self.decider_ = ONES & self.relevant_bits_
        for mask in unique_masks:
            self.decider_ &= mask

        self.shift_ = ctz(self.decider_)

        if self.decider_ == 0:
            return

        for insn in self.insns_:
            group = self.instr_dict_[insn]["enc_int"] & self.decider_
            if group not in self.unique_groups_.keys():
                self.unique_groups_[group] = [insn]
            else:
                self.unique_groups_[group].append(insn)

        for group, group_insns in self.unique_groups_.items():
            if len(group_insns) > 1:
                self.children_[group] = Node(
                    group_insns,
                    self.relevant_bits_ & ~self.decider_,
                    self.instr_dict_,
                    group,
                    self.decider_,
                )
            else:
                self.decided_insns_.append(group_insns[0])

    def print_subtree(self, depth: int):
        print(f"{"- "*depth}Decider: {self.decider_:x}")
        print(f"{"- "*depth}Decided: {self.decided_insns_}")
        for child in self.children_.values():
            child.print_subtree(depth + 1)

    def gen_decoder(self, depth: int = 0) -> tuple[str, str]:
        # TODO: add whole group chain as function name!
        indent = "  "
        indent_p = "    "
        defs = ""
        decls = ""
        dfext = "" if depth == 0 else f"_0x{self.group_:x}"
        decls += (
            f"auto decode{dfext}(CPU &cpu, JIT &jit, Instruction const insn) -> void;\n"
        )
        defs += (
            f"auto decode{dfext}(CPU &cpu, JIT &jit, Instruction const insn) -> void {{\n"
        )
        defs += f"{indent}switch ({insn_compress_cpp(self.decider_)}) {{\n"
        if len(self.decided_insns_) > 0:
            defs += f"{indent}// Decided at depth {depth}\n"
            for decided_insn in self.decided_insns_:
                subdec = self.instr_dict_[decided_insn]["match_int"] & self.decider_
                defs += f"{indent}case 0x{compress_bits(subdec, self.decider_):x}:\n"
                varfields = self.instr_dict_[decided_insn]["variable_fields"]
                varfield_args = ""
                for varfield in varfields:
                    varfield_args += f", extract_{varfield}(insn)"
                defs += f"{indent_p}insn_{decided_insn}(cpu, jit{varfield_args});\n"
                defs += f"{indent_p}break;\n"
        for group, cnode in self.children_.items():
            defs += f"{indent}case 0x{compress_bits(group, self.decider_):x}:\n"
            defs += f"{indent_p}decode_0x{group:x}(cpu, jit, insn);\n"
            defs += f"{indent_p}break;\n"
        defs += f"{indent}default:\n"
        defs += f"{indent_p}// Illegal instruction\n"
        defs += f"{indent_p}break;\n"
        defs += f"{indent}}}\n"
        defs += "}\n\n"
        for group, cnode in self.children_.items():
            cdef, cdecl = cnode.gen_decoder(depth + 1)
            defs += cdef
            decls += cdecl
        return defs, decls


def cpp_header() -> str:
    headers = """\
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <utility/utility.hpp>
#include <decoder/decoder_util_v2.hpp>
#include <decoder/instructions.hpp>
#include <jit/jit.hpp>
#include <jit/jit_im.hpp>
#include <jit/jit_zicsr.hpp>\n
"""
    return headers


def gen_insn_decls(sorted_dict: dict, unique_exts: set) -> None:

    with open(DECODER_INCL / "instructions.hpp", "w", encoding="utf-8") as insn_hpp:
        insn_hpp.write(f"// AUTO-GENERATED {UTC_NOW}\n")
        insn_hpp.write(f"// Extensions {unique_exts}\n\n")
        insn_hpp.write("#pragma once\n\n")
        insn_hpp.write("#include <cpu/cpu.hpp>\n")
        insn_hpp.write("#include <architecture/riscv.hpp>\n")
        insn_hpp.write("#include <jit/jit.hpp>\n")
        current_ext = ""
        for key, value in sorted_dict.items():
            if value["extension"][0] != current_ext:
                current_ext = value["extension"][0]
                insn_hpp.write(f"\n// Extension: {current_ext}\n\n")
            varfield_args = ""
            for varfield in value["variable_fields"]:
                varfield_args += ", reg_t const " + varfield
            insn_hpp.write(
                f"auto insn_{key} (CPU &cpu, [[maybe_unused]] JIT &jit{varfield_args}) -> void;\n"
            )


def main():
    dict_file = SCRIPT_DIR / "instr_dict.json"
    with open(dict_file, "r", encoding="utf-8") as instr_json:
        instr_dict: dict = json.load(instr_json)

        for info in instr_dict.values():
            info["enc_int"] = int(info["encoding"].replace("-", "0"), 2)
            info["mask_int"] = int(info["mask"][2:], 16)
            info["match_int"] = int(info["match"][2:], 16)

        root: Node = Node(list(instr_dict.keys()), ONES, instr_dict, 0)
        sorted_dict = dict(
            sorted(instr_dict.items(), key=lambda item: item[1]["extension"])
        )
        unique_exts = set([value["extension"][0] for value in sorted_dict.values()])
        decoder_cpp.write(f"// AUTO-GENERATED {UTC_NOW}\n")
        decoder_cpp.write(f"// Extensions {unique_exts}\n\n")
        decoder_cpp.write(cpp_header())
        defs, decls = root.gen_decoder()
        decoder_cpp.write(decls)
        decoder_cpp.write("\n")
        decoder_cpp.write(defs)

        gen_insn_decls(sorted_dict, unique_exts)


if __name__ == "__main__":
    main()
