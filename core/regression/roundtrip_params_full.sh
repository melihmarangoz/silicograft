#!/bin/bash
# End-to-end proof that params_full.txt is a complete params.txt (core/PARAMETERS.md): run a dental case, start a
# fresh run folder of the same build with that run's params_full.txt as its params.txt, run it with the same seed,
# and compare every file of the two runs with cmp (params_used.txt and params_full.txt included). Passes only when
# both runs exit 0 and every file is identical (compare_lib.sh, nothing allowed on one side only).
# Usage: core/regression/roundtrip_params_full.sh <repo> <work_dir>
# Case: Hong m3b beta-TCP with FE (hong_m3b_B_btcp_300_s1 of run_regression.sh), seed 1, CalculiX 1 thread.
# Needs g++, ccx, /usr/bin/time and PY (default ~/venv/bin/python) with gmsh, meshio, numpy. About 1 min.
set -u
[ $# -ge 2 ] || { echo "usage: $0 <repo> <work_dir>"; exit 2; }
R="$(cd "$1" && pwd)"; W="$2"; PY="${PY:-$HOME/venv/bin/python}"
mkdir -p "$W"; W="$(cd "$W" && pwd)"
L() { echo "[$(date '+%F %T')] $*" | tee -a "$W/progress.log"; }
RES="$W/results.csv"; echo "case,file,result" > "$RES"
. "$R/core/regression/compare_lib.sh"
ALWAYS_ALLOWED_NEW=""   # both runs are core runs: params_full.txt must exist on both sides and be identical
PARAMS="raw_daily=1;stimulus_mode=1;lower_window=0;farfield_strain=0.0003;late_factor=0.25;activity_days=15;remodel_rate=0.03;remodel_day=28;remodel_rate2=0.005;remodel_day2=60;granule_fraction=0.52;tcp_k=0.031;tcp_lag=6;tcp_diff_mult=0.1;tcp_inhibit_days=1000;tcp_inhibit_graded=1;tcp_inhibit_prolif=1"
M="$W/meshes/dog"
if [ ! -f "$M/model_info.h" ]; then
  L "mesh: Hong dog socket"; mkdir -p "$W/meshes"
  "$PY" "$R/dental/geometry/socket_geometry.py" --out "$M" > "$W/meshes/dog.log" 2>&1 || { L "mesh FAILED"; exit 1; }
fi
B="$W/build"; rm -rf "$B" "$W/a" "$W/b"
SG_SOURCE=roundtrip "$R/dental/tools/prepare_run.sh" "$M" "$B" > "$W/build.log" 2>&1 || { L "build FAILED"; exit 1; }
run() { # $1 run folder
  (cd "$1" && SG_CCX_THREADS=1 OMP_NUM_THREADS=1 /usr/bin/time -f "%e s %M kB" -o time.txt ./mechanobio 1 > log.txt 2>&1 < /dev/null; echo "exit $?" >> time.txt)
  L "  $(basename "$1"): $(tr '\n' ' ' < "$1/time.txt")"
}
mkdir -p "$W/a"; cp -a "$B/." "$W/a/"; echo "$PARAMS" | tr ';' '\n' | sed 's/=/ /' > "$W/a/params.txt"
L "run a: the case deck ($(wc -l < "$W/a/params.txt") keys)"; run "$W/a"
[ -f "$W/a/params_full.txt" ] || { L "FAILED: run a wrote no params_full.txt"; exit 1; }
mkdir -p "$W/b"; cp -a "$B/." "$W/b/"; cp "$W/a/params_full.txt" "$W/b/params.txt"
L "run b: params.txt = params_full.txt of run a ($(grep -vc '^#' "$W/b/params.txt") keys)"; run "$W/b"
if compare roundtrip "$W/a" "$W/b"; then
  L "PASS: $(grep -c ',identical$' "$RES") files identical, params_used.txt and params_full.txt included"; exit 0
fi
L "FAILED: see $RES"; exit 1
