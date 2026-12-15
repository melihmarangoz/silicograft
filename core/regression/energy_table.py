"""Energy per run: join the run times (energy/runs.csv) with the machine's sampled power (power.csv).

Usage: python3 energy_table.py runs.csv power.csv
Each run's energy is the time integral of the reported power between its start and end (trapezoids over the
distinct reports inside the run, plus the edges). The baseline is the median of the reports in the 70 s before
the first run (the machine without our runs); "above baseline" subtracts it. The pool reports about once a
minute, so a 5-minute run holds only 3-5 reports. Prints a Markdown table.
"""
import csv, statistics, sys

runs = list(csv.DictReader(open(sys.argv[1])))
pw = {}
for r in csv.DictReader(open(sys.argv[2])):
    try:
        pw[int(float(r["report_epoch"]))] = float(r["power_w"])
    except (ValueError, KeyError):
        pass
t = sorted(pw)


def energy(a, b):
    pts = [(x, pw[x]) for x in t if a <= x <= b]
    before = [x for x in t if x < a]
    after = [x for x in t if x > b]
    if before: pts.insert(0, (a, pw[before[-1]]))
    if after: pts.append((b, pw[after[0]]))
    e = sum((x2 - x1) * (p1 + p2) / 2 for (x1, p1), (x2, p2) in zip(pts, pts[1:]))
    return e / 3600.0, len([x for x in t if a <= x <= b]), (e / (b - a) if b > a else float("nan"))


first = min(float(r["start_epoch"]) for r in runs)
base = [pw[x] for x in t if first - 75 <= x < first]
base_w = statistics.median(base) if base else float("nan")
print(f"Baseline before the first run: {base_w:.1f} W ({len(base)} reports)\n")
print("| OMP threads | wall time (s) | power reports in run | mean power (W) | energy (Wh) | above baseline (Wh) |")
print("|---|---|---|---|---|---|")
for r in runs:
    a, b = float(r["start_epoch"]), float(r["end_epoch"])
    wh, n, mean_w = energy(a, b)
    print(f"| {r['threads']} | {b - a:.0f} | {n} | {mean_w:.1f} | {wh:.2f} | {wh - base_w * (b - a) / 3600:.2f} |")
