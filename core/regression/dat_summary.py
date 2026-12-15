#!/usr/bin/env python3
"""Compare the tables of a CalculiX .dat file with a stored summary, within a small tolerance (stdlib only).

Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).

Used by core/regression/check_golden.sh when a .dat file differs from its md5 sum. Another build of the same CalculiX
version can change the last printed digit of a few values (core/regression/README.md, "Machines"). The summary holds, per
table and column: the number of values, the smallest, the largest, the sum and the sum of squares.
Usage: core/regression/dat_summary.py store <file.dat> <summary.csv>
       core/regression/dat_summary.py check <file.dat> <summary.csv>   exit 1 if a number is outside the tolerance
"""
import re
import sys

TOL_ABS = 2e-9   # smallest and largest value; the largest difference measured between two builds is 1e-9
TOL_REL = 1e-8   # the two sums, relative to sqrt(n x sum of squares) and to the sum of squares; measured: 1.4e-10
NUM = re.compile(r"[-+]?\d\.\d+E[-+]\d+")


def summary(path):
    rows, name, cols = [], None, []
    nan = re.compile(r"nan|inf", re.I)

    def flush():
        if name is None:
            return
        for c, v in enumerate(cols):
            rows.append([name, c + 1, len(v), min(v), max(v), sum(v), sum(x * x for x in v)])

    for line in open(path):
        if "and time" in line:
            flush()
            name, cols = line.split("(")[0].strip(), []
        elif name is not None:
            if nan.search(line):
                raise ValueError(f"{path}: not a number: {line.strip()}")
            for c, t in enumerate(NUM.findall(line)):
                if c == len(cols):
                    cols.append([])
                cols[c].append(float(t))
    flush()
    return rows


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in ("store", "check"):
        print(__doc__.split("Usage: ")[1])
        return 2
    mode, dat, ref = sys.argv[1:]
    new = summary(dat)
    if mode == "store":
        with open(ref, "w") as f:
            f.write("table,column,values,min,max,sum,sum_of_squares\n")
            for r in new:
                f.write(",".join([r[0], str(r[1]), str(r[2])] + [repr(x) for x in r[3:]]) + "\n")
        return 0
    old = [line.rstrip("\n").split(",") for line in open(ref)][1:]
    if not old or [r[:3] for r in old] != [[r[0], str(r[1]), str(r[2])] for r in new]:
        print(f"{dat}: the tables do not have the stored columns and number of values")
        return 1
    bad, worst_abs, worst_rel = 0, 0.0, 0.0
    for o, n in zip(old, new):
        lo, hi, s, q = (float(x) for x in o[3:])
        a = max(abs(lo - n[3]), abs(hi - n[4]))
        scale = (n[2] * q) ** 0.5
        r = max(abs(s - n[5]) / scale if scale else abs(n[5]), abs(q - n[6]) / q if q else abs(n[6]))
        worst_abs, worst_rel = max(worst_abs, a), max(worst_rel, r)
        if not (a <= TOL_ABS and r <= TOL_REL):
            bad += 1
            print(f"{dat}: {o[0]} column {o[1]}: min/max differ by {a:.2e} (limit {TOL_ABS:g}), sums by {r:.2e} "
                  f"relative (limit {TOL_REL:g})")
    if not bad:
        print(f"min/max within {worst_abs:.1e} (limit {TOL_ABS:g}), sums within {worst_rel:.1e} (limit {TOL_REL:g})")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
