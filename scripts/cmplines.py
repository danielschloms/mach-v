#!/usr/bin/env python3

import pathlib
import sys

def main(p1: pathlib.Path, p2: pathlib.Path) -> None:
    with open(p1, "r", encoding="utf-8") as t1, open(p2, "r", encoding="utf-8") as t2:
        remain = 100000000
        while(remain != 0):
            l1 = t1.readline()
            l2 = t2.readline()

            if not l1 and not l2:
                print("End")
                return

            if not l1:
                l1 = "---\n"

            if not l2:
                l2 = "---\n"

            if l1 == l2:
                print(l1, end="")
            else:
                print("DIFF")
                print(f"{p1.stem}: {l1[:-1]} | {p2.stem}: {l2[:-1]}")
                remain = min(remain, 10)
            remain -= 1


if __name__ == "__main__":
    if len(sys.argv) != 3:
        exit(1)
    main(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]))
