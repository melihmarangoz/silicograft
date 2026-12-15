#!/bin/bash
# Regression of the shared core (core/src) against the two old copies (dental/src, long_bone/src): the same
# inputs, seeds and thread counts for an old and a new binary, then cmp of every output file.
# Usage (see REPORT.md): core/regression/run_regression.sh <repo> <work_dir> [dental|long_bone|all]
# The old side is built from LEGACY_REPO (default <repo>): since 2026-11-29 the legacy copies exist only in commit
# 460bb35, so from a later commit set LEGACY_REPO to a checkout of that commit (core/regression/README.md).
# Needs g++, ccx (CalculiX) on PATH and PY (default ~/venv/bin/python) with gmsh, meshio, numpy.
# Load limit: at most two runs at once (old and new of one case). CalculiX runs on 1 thread for the dental cases
# and on LB_THREADS (default 1) for the long bone, the same for old and new. With more than one thread CalculiX
# 2.21 is not repeatable bit for bit even at the same thread count (REPORT.md), so the byte comparison needs 1.
# Writes <work_dir>/progress.log and <work_dir>/results.csv (case,file,result). Exits 1 when any case failed
# (compare_lib.sh); a case gets its done marker only when it passed, so a rerun repeats the failed ones.
set -u
R="$(cd "$1" && pwd)"; W="$2"; WHAT="${3:-all}"
PY="${PY:-$HOME/venv/bin/python}"; LB_DAYS="${LB_DAYS:-20}"; LB_THREADS="${LB_THREADS:-1}"
LR="$(cd "${LEGACY_REPO:-$R}" && pwd)"
if { [ "$WHAT" != long_bone ] && [ ! -d "$LR/dental/src" ]; } || { [ "$WHAT" != dental ] && [ ! -d "$LR/long_bone/src" ]; }; then
  echo "STOP: no legacy copies in $LR; set LEGACY_REPO to a checkout that has them (core/regression/README.md)"; exit 2
fi
mkdir -p "$W"; W="$(cd "$W" && pwd)"
L() { echo "[$(date '+%F %T')] $*" | tee -a "$W/progress.log"; }
RES="$W/results.csv"; [ -f "$RES" ] || echo "case,file,result" > "$RES"

. "$(dirname "$0")/compare_lib.sh"
FAILED=0

if [ "$WHAT" = all ] || [ "$WHAT" = dental ]; then
  M="$W/meshes/dog"
  if [ ! -f "$M/model_info.h" ]; then
    L "mesh: Hong dog socket (dental/geometry/socket_geometry.py, defaults)"
    mkdir -p "$W/meshes"; $PY "$R/dental/geometry/socket_geometry.py" --out "$M" > "$W/meshes/dog.log" 2>&1 || { L "mesh FAILED"; exit 1; }
  fi
  # build variants: name | g++ flags
  while IFS='|' read -r b flags; do
    [ -z "$b" ] && continue
    for side in old new; do
      d="$W/builds/${b}_$side"; [ -x "$d/mechanobio" ] && continue
      L "build $b ($side) $flags"
      SG_CORE=$([ $side = new ] && echo 1 || echo 0) SG_SOURCE=regression "$([ $side = new ] && echo "$R" || echo "$LR")/dental/tools/prepare_run.sh" "$M" "$d" $flags > /dev/null 2>&1 || { L "build $b $side FAILED"; exit 1; }
    done
  done <<'LIST'
d56|
d182|-DNUMBER_ITERATIONS_OVERRIDE=182
d56_upstream|-DSG_UPSTREAM_COUNTING
d56_claes|-DCLAES_HEIGELE_BASMA_POZITIF
LIST
  # cases: name | build | seed | params (k=v;k=v)
  while IFS='|' read -r c b seed params; do
    [ -z "$c" ] && continue
    [ -f "$W/runs/$c/done" ] && continue
    for side in old new; do
      d="$W/runs/$c/$side"; rm -rf "$d"; mkdir -p "$d"
      cp -a "$W/builds/${b}_$side/." "$d/"
      echo "$params" | tr ';' '\n' | sed 's/=/ /' | grep -v '^$' > "$d/params.txt" || true
    done
    L "run $c (build $b, seed $seed): old and new in parallel"
    for side in old new; do
      ( cd "$W/runs/$c/$side" && SG_CCX_THREADS=1 /usr/bin/time -f "%e s %M kB" -o time.txt ./mechanobio "$seed" > log.txt 2>&1; echo "exit $?" >> time.txt ) &
    done
    wait
    L "  old: $(tr '\n' ' ' < "$W/runs/$c/old/time.txt") new: $(tr '\n' ' ' < "$W/runs/$c/new/time.txt")"
    if compare "$c" "$W/runs/$c/old" "$W/runs/$c/new"; then touch "$W/runs/$c/done"; else FAILED=$((FAILED+1)); fi
  done <<'LIST'
hong_m3b_E_fitted_s1|d56|1|force_stimulus=2;raw_daily=1;late_factor=0.25;activity_days=15;remodel_rate=0.03;remodel_day=28;remodel_rate2=0.005;remodel_day2=60
hong_m3b_T_graded_s1|d56|1|force_stimulus=2;raw_daily=1;late_factor=0.25;activity_days=15;remodel_rate=0.03;remodel_day=28;remodel_rate2=0.005;remodel_day2=60;granule_fraction=0.52;tcp_k=0.031;tcp_lag=6;tcp_diff_mult=0.1;tcp_inhibit_days=1000;tcp_inhibit_graded=1;tcp_inhibit_prolif=1
hong_m3b_B_btcp_300_s1|d56|1|raw_daily=1;stimulus_mode=1;lower_window=0;farfield_strain=0.0003;late_factor=0.25;activity_days=15;remodel_rate=0.03;remodel_day=28;remodel_rate2=0.005;remodel_day2=60;granule_fraction=0.52;tcp_k=0.031;tcp_lag=6;tcp_diff_mult=0.1;tcp_inhibit_days=1000;tcp_inhibit_graded=1;tcp_inhibit_prolif=1
l2a_mechanostat_fe_s3|d182|3|iterations=90;raw_daily=1;stimulus_mode=1;lower_window=0;late_factor=0.25;remodel_rate=0;turnover_mode=1;woven_turnover=0.04;turnover_day=25;lamellar_frac=0.2;bone_setpoint=0.3;mechanostat=1
m1_baseline_s1|d56|1|
m1_upstream_counting_s1|d56_upstream|1|
m1_claes_sign_s1|d56_claes|1|
LIST
  # the committed milestone-3b outputs (dental/hong/results/m3b/final_runs) against the old binary
  for c in E_fitted_s1 T_graded_s1 B_btcp_300_s1; do
    for f in statistics.csv zones.csv differentiation.txt; do
      ref="$R/dental/hong/results/m3b/final_runs/$c/$f"; [ -f "$ref" ] || continue
      if cmp -s "$ref" "$W/runs/hong_m3b_$c/old/$f"; then echo "committed_m3b_$c,$f,identical" >> "$RES"; else echo "committed_m3b_$c,$f,DIFFERS" >> "$RES"; FAILED=$((FAILED+1)); fi
    done
  done
  L "dental done"
fi

if [ "$WHAT" = all ] || [ "$WHAT" = long_bone ]; then
  AG="$W/meshes/ag_h1.7_bagsiz"
  if [ ! -f "$AG/model_bilgi.h" ]; then
    L "mesh: long bone, callus elements 1.7 mm, unbonded plate (long_bone/geometri/uzun_kemik_geometri.py)"
    mkdir -p "$W/meshes"; (cd "$R/long_bone" && $PY geometri/uzun_kemik_geometri.py --kallus-boyu 1.7 --cikti "$AG" > "$W/meshes/lb.log" 2>&1) || { L "mesh FAILED"; exit 1; }
  fi
  c="lb_bagsiz_orijinal_t12345_d${LB_DAYS}_omp$LB_THREADS"
  if [ ! -f "$W/runs/$c/done" ]; then
    for side in old new; do
      d="$W/runs/$c/$side"; rm -rf "$d"; mkdir -p "$W/runs/$c"
      SG_CORE=$([ $side = new ] && echo 1 || echo 0) "$([ $side = new ] && echo "$R" || echo "$LR")/long_bone/araclar/kosu_hazirla.sh" "$AG" "$d" orijinal -DNUMBER_ITERATIONS_OVERRIDE=$LB_DAYS > /dev/null 2>&1 || { L "long-bone build $side FAILED"; exit 1; }
    done
    L "run $c: old and new in parallel, OMP_NUM_THREADS=$LB_THREADS each"
    for side in old new; do
      ( cd "$W/runs/$c/$side" && OMP_NUM_THREADS=$LB_THREADS /usr/bin/time -f "%e s %M kB" -o time.txt ./mechanobio 12345 > kosu_log.txt 2>&1; echo "exit $?" >> time.txt ) &
    done
    wait
    L "  old: $(tr '\n' ' ' < "$W/runs/$c/old/time.txt") new: $(tr '\n' ' ' < "$W/runs/$c/new/time.txt")"
    # the new binary also writes params_used.txt (REPORT.md); the old one does not
    if compare "$c" "$W/runs/$c/old" "$W/runs/$c/new" params_used.txt; then touch "$W/runs/$c/done"; else FAILED=$((FAILED+1)); fi
  fi
  L "long bone done"
fi
if [ "$FAILED" -gt 0 ]; then L "FAILED ($WHAT): $FAILED case(s) or committed files failed, see $RES"; exit 1; fi
L "ALL DONE ($WHAT): every case passed"
