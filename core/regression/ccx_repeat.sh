#!/bin/bash
# Is CalculiX repeatable on the long-bone deck? Runs the long-bone binary (core/src; the 2026-11-25 run used the legacy
# long_bone/src, removed on 2026-11-29) twice in parallel (same seed, same
# thread count, 7 iterations: the arrays need at least 6) and compares the .dat, the day-0 stimulus and the counts.
# Usage (after run_regression.sh built the mesh): ccx_repeat.sh <repo> <work_dir> <threads>
R="$(cd "$1" && pwd)"; W="$2/ccx_repeat_t$3"; T="$3"
mkdir -p "$W"; cd "$W"
for r in a b; do rm -rf $r; "$R/long_bone/araclar/kosu_hazirla.sh" "$2/meshes/ag_h1.7_bagsiz" "$W/$r" orijinal -DNUMBER_ITERATIONS_OVERRIDE=7 > /dev/null; done
echo "[$(date +%T)] long-bone binary twice, OMP_NUM_THREADS=$T, 7 iterations"
for r in a b; do (cd $r && OMP_NUM_THREADS=$T ./mechanobio 12345 > kosu_log.txt 2>&1) & done; wait
for f in without_scaffold.dat stimulus_0.bin istatistik.csv; do cmp -s a/$f b/$f && echo "$f identical" || echo "$f DIFFERS"; done
echo REPEAT-DONE
