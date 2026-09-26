#!/usr/bin/env python3

import json
import pathlib

ROOT_DIR = pathlib.Path(__file__).parent
ONES = 0xFFFFFFFF


class Node:
    def __init__(self, insns: list[str], relevant_bits: int, instr_dict: dict):
        self.insns_ = insns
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
                )
            else:
                self.decided_insns_.append(group_insns[0])

    def print_subtree(self, depth: int):
        print(f"{"- "*depth}Decider: {self.decider_:x}")
        print(f"{"- "*depth}Decided: {self.decided_insns_}")
        for child in self.children_.values():
            child.print_subtree(depth + 1)

    def gen_decoder(self, depth: int = 0):
        indent = " " * (2 * depth + (2 if depth == 0 else 4))
        indent_p = " " * (2 * depth + (4 if depth == 0 else 6))
        indent_pp = " " * (2 * depth + (6 if depth == 0 else 8))
        print(f"{indent}switch(insn & {self.decider_:x}) {{")
        if len(self.decided_insns_) > 0:
            print(f"{indent_p}// Decided at depth {depth}")
            for decided_insn in self.decided_insns_:
                subdec = self.instr_dict_[decided_insn]["match_int"] & self.decider_
                print(f"{indent_p}case 0x{subdec:x}:")
                print(f"{indent_pp}{decided_insn.upper()}")
                print(f"{indent_pp}return;")
        ci = 0
        for group, cnode in self.children_.items():
            print(f"{indent_p}case 0x{group:x}:")
            cnode.gen_decoder(depth + 1)
            ci += 1
        print(f"{indent}default:")
        print(f"{indent_p}// Illegal instruction")
        print(f"{indent_p}return;")
        print(f"{indent}}}")


def main():
    dict_file = ROOT_DIR / "instr_dict.json"
    with open(dict_file, "r", encoding="utf-8") as instr_json:
        instr_dict: dict = json.load(instr_json)

        for info in instr_dict.values():
            info["enc_int"] = int(info["encoding"].replace("-", "0"), 2)
            info["mask_int"] = int(info["mask"][2:], 16)
            info["match_int"] = int(info["match"][2:], 16)

        root: Node = Node(list(instr_dict.keys()), ONES, instr_dict)
        # root.print_subtree(0)
        print("auto decode(uint32_t insn) -> void {")
        root.gen_decoder()
        print("}")


if __name__ == "__main__":
    main()
