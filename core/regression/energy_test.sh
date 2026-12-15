#!/bin/bash
# Energy per run of the core binary at several CalculiX thread counts (REPORT.md, "Energy per run").
# Usage (after run_regression.sh built the long-bone mesh):
#   core/regression/energy_test.sh <repo> <work_dir> [days] [threads...]   (default: 10 days, 8 16 24)
# One run at a time (the load limit allows 24 threads only for this short test). Writes
# <work_dir>/energy/runs.csv: threads,start_epoch,end_epoch,wall_s,exit. The machine's power is sampled outside
# the test and joined by time in energy_table.py.
set -u
R="$(cd "$1" && pwd)"; W="$(cd "$2" && pwd)"; DAYS="${3:-10}"; shift 3 2>/dev/null || shift $#
TH="${*:-8 16 24}"
AG="$W/meshes/ag_h1.7_bagsiz"; E="$W/energy"; mkdir -p "$E"
L() { echo "[$(date '+%F %T')] $*" | tee -a "$W/progress.log"; }
[ -f "$E/runs.csv" ] || echo "threads,start_epoch,end_epoch,wall_s,exit" > "$E/runs.csv"
for t in $TH; do
  d="$E/t$t"; rm -rf "$d"
  SG_CORE=1 "$R/long_bone/araclar/kosu_hazirla.sh" "$AG" "$d" orijinal -DNUMBER_ITERATIONS_OVERRIDE=$DAYS > /dev/null 2>&1 || { L "energy build t$t FAILED"; exit 1; }
  L "energy run: long bone $DAYS days, OMP_NUM_THREADS=$t"
  s=$(date +%s.%N)
  (cd "$d" && OMP_NUM_THREADS=$t ./mechanobio 12345 > kosu_log.txt 2>&1); ec=$?
  e=$(date +%s.%N)
  echo "$t,$s,$e,$(echo "$e - $s" | bc),$ec" >> "$E/runs.csv"
  L "  threads $t: $(echo "$e - $s" | bc) s, exit $ec"
  # same thread count, same outputs? (the regression's long-bone check uses LB_THREADS)
  md5sum "$d"/istatistik.csv "$d"/lattice_*.raw | sed "s|$d/||" > "$d/md5.txt"
  sleep 60  # let the machine settle between runs (idle power between runs)
done
L "energy test done"
