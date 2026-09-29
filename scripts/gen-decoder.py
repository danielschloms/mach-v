#!/usr/bin/env python3

import json
import pathlib

SCRIPT_DIR = pathlib.Path(__file__).parent
ROOT_DIR = SCRIPT_DIR.parent
DECODER_PATH = ROOT_DIR / "src" / "decoder" / "treedecoder.cpp"
ONES = 0xFFFFFFFF
COMPRESSED_MASK = 0x3
OPCODE_MAJOR_MASK = 0x7C

decoder_cpp = open(DECODER_PATH, "w", encoding="utf-8")


class Node:
    def __init__(
        self,
        insns: list[str],
        relevant_bits: int,
        instr_dict: dict,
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
                    self.decider_,
                )
            else:
                self.decided_insns_.append(group_insns[0])

    def print_subtree(self, depth: int):
        print(f"{"- "*depth}Decider: {self.decider_:x}")
        print(f"{"- "*depth}Decided: {self.decided_insns_}")
        for child in self.children_.values():
            child.print_subtree(depth + 1)

    def gen_decoder(self, depth: int = 0):
        indent = " " * (2 * depth + 2)
        indent_p = " " * (2 * depth + 4)
        decoder_cpp.write(f"{indent}switch (insn & 0x{self.decider_:x}) {{\n")
        if len(self.decided_insns_) > 0:
            decoder_cpp.write(f"{indent}// Decided at depth {depth}\n")
            for decided_insn in self.decided_insns_:
                subdec = self.instr_dict_[decided_insn]["match_int"] & self.decider_
                decoder_cpp.write(f"{indent}case 0x{subdec:x}:\n")
                decoder_cpp.write(f'{indent_p}(void)"{decided_insn.upper()}";\n')
                decoder_cpp.write(f"{indent_p}return;\n")
        ci = 0
        for group, cnode in self.children_.items():
            decoder_cpp.write(f"{indent}case 0x{group:x}:\n")
            cnode.gen_decoder(depth + 1)
            ci += 1
        decoder_cpp.write(f"{indent}default:\n")
        decoder_cpp.write(f"{indent_p}// Illegal instruction\n")
        decoder_cpp.write(f"{indent_p}return;\n")
        decoder_cpp.write(f"{indent}}}\n")


def cpp_header() -> str:
    headers = """\
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <jit/jit.hpp>
#include <jit/jit_im.hpp>
#include <jit/jit_zicsr.hpp>\n
"""
    return headers


def main():
    dict_file = SCRIPT_DIR / "instr_dict.json"
    with open(dict_file, "r", encoding="utf-8") as instr_json:
        instr_dict: dict = json.load(instr_json)

        for info in instr_dict.values():
            info["enc_int"] = int(info["encoding"].replace("-", "0"), 2)
            info["mask_int"] = int(info["mask"][2:], 16)
            info["match_int"] = int(info["match"][2:], 16)

        root: Node = Node(list(instr_dict.keys()), ONES, instr_dict)
        decoder_cpp.write(cpp_header())
        decoder_cpp.write("auto decode(Instruction insn) -> void {\n")
        root.gen_decoder()
        decoder_cpp.write("}\n")


if __name__ == "__main__":
    main()
