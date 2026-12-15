#!/bin/bash
# Golden-output check of core/src: three short cases run with the current binary and compared by md5 with the
# outputs stored in core/regression/golden/ (made on 2026-11-29 from the merged tree, after the last regression
# against the legacy copies passed; see golden/MANIFEST.txt). This is the day-to-day and CI check now that
# dental/src and long_bone/src are gone (they live on in commit 460bb35, core/regression/README.md).
#   dental_bio   Hong m3b empty socket, biology only (force_stimulus 2), 56 iterations, seed 1   (~2 s)
#   dental_fe    Hong m3b beta-TCP, FE on (CalculiX, 1 thread), 56 iterations, seed 1             (~20 s)
#   long_bone    long bone, unbonded plate, original sign, 20 days, seed 12345, CalculiX 1 thread (~3-4 min)
# Usage: core/regression/run_golden.sh <repo> <work_dir> [check|store] [case ...]
#   check (default): build, run, then core/regression/check_golden.sh per case; exit 1 if any file differs.
#   store: build, run, then write golden/<case>.md5 and golden/MANIFEST.txt (only after a passing regression).
# Needs g++, ccx (CalculiX), /usr/bin/time and PY (default ~/venv/bin/python, else python3) with gmsh, meshio,
# numpy. The md5 sums hold for the toolchain in MANIFEST.txt (g++, CalculiX, gmsh): a different compiler or
# CalculiX can change the last bits of FE outputs, and a different gmsh can change the mesh, without any change in
# the model. A CalculiX .dat whose sum differs is compared with its stored summary within a tolerance (dat_summary.py;
# README.md, "Machines"); no other file is. On a mismatch the check says which files differ and whether the toolchain differs from the manifest.
set -u
[ $# -ge 2 ] || { echo "usage: $0 <repo> <work_dir> [check|store] [case ...]"; exit 2; }
R="$(cd "$1" && pwd)"; W="$2"; MODE="${3:-check}"; shift 2; [ $# -gt 0 ] && shift; ONLY="$*"
case "$MODE" in check|store) ;; *) echo "STOP: mode must be check or store, not '$MODE'"; exit 2 ;; esac
PY="${PY:-$HOME/venv/bin/python}"; [ -x "$PY" ] || PY="$(command -v python3)"
G="$R/core/regression/golden"
for t in g++ ccx md5sum; do command -v "$t" > /dev/null || { echo "STOP: $t not on PATH"; exit 2; }; done
[ -x /usr/bin/time ] || { echo "STOP: /usr/bin/time missing (apt install time)"; exit 2; }
mkdir -p "$W"; W="$(cd "$W" && pwd)"
L() { echo "[$(date '+%F %T')] $*" | tee -a "$W/progress.log"; }

# case | model | build flags | seed | params (k=v;k=v): the same as the cases of the same name in the legacy
# run_regression.sh (hong_m3b_E_fitted_s1, hong_m3b_B_btcp_300_s1, lb_bagsiz_orijinal_t12345_d20_omp1)
CASES=$(cat <<'LIST'
dental_bio|dental||1|force_stimulus=2;raw_daily=1;late_factor=0.25;activity_days=15;remodel_rate=0.03;remodel_day=28;remodel_rate2=0.005;remodel_day2=60
dental_fe|dental||1|raw_daily=1;stimulus_mode=1;lower_window=0;farfield_strain=0.0003;late_factor=0.25;activity_days=15;remodel_rate=0.03;remodel_day=28;remodel_rate2=0.005;remodel_day2=60;granule_fraction=0.52;tcp_k=0.031;tcp_lag=6;tcp_diff_mult=0.1;tcp_inhibit_days=1000;tcp_inhibit_graded=1;tcp_inhibit_prolif=1
long_bone|long_bone|-DNUMBER_ITERATIONS_OVERRIDE=20|12345|
LIST
)
# files that are not model outputs (the list of compare_lib.sh), and mesh_summary.json: a copy of the mesh's
# summary that holds the mesh folder's path ("out"), so it differs with the work dir; the mesh files themselves
# (node and element files, CalculiX template, lattice_init.raw, the model header) are in the lists
skip() { case "$(basename "$1")" in mechanobio|build_info.txt|derleme_bilgisi.txt|log.txt|kosu_log.txt|ccx_log.txt|time.txt|params.txt|run.sh|ortam.sh|mesh_summary.json) return 0;; esac; return 1; }
toolchain() { # the lines MANIFEST.txt records and a check compares
  echo "g++: $(g++ --version | head -1)"
  local t; t="$(mktemp -d)"; echo "ccx: $(cd "$t" && timeout 10 ccx -v 2>&1 < /dev/null | grep -m1 -v '^[[:space:]]*$')"; rm -rf -- "$t"
  echo "gmsh: $("$PY" -c 'import gmsh; print(gmsh.__version__)' 2>&1)"
}

L "golden $MODE of $R${ONLY:+, cases $ONLY}"
toolchain > "$W/toolchain.txt"; while IFS= read -r l; do L "  $l"; done < "$W/toolchain.txt"
FAIL=0; N=0
while IFS='|' read -r c model flags seed params <&3; do
  [ -z "$c" ] && continue
  [ -n "$ONLY" ] && case " $ONLY " in *" $c "*) ;; *) continue ;; esac
  N=$((N+1)); d="$W/runs/$c"; rm -rf "$d"
  if [ "$model" = dental ]; then
    m="$W/meshes/dog"
    if [ ! -f "$m/model_info.h" ]; then L "mesh: Hong dog socket"; mkdir -p "$W/meshes"
      "$PY" "$R/dental/geometry/socket_geometry.py" --out "$m" > "$W/meshes/dog.log" 2>&1 || { L "mesh FAILED (meshes/dog.log)"; exit 1; }; fi
    SG_SOURCE=golden "$R/dental/tools/prepare_run.sh" "$m" "$d" $flags > "$W/build_$c.log" 2>&1 || { L "build $c FAILED"; FAIL=$((FAIL+1)); continue; }
    log=log.txt; env=(SG_CCX_THREADS=1 OMP_NUM_THREADS=1)
  else
    m="$W/meshes/ag_h1.7_bagsiz"
    if [ ! -f "$m/model_bilgi.h" ]; then L "mesh: long bone, callus 1.7 mm, unbonded plate"; mkdir -p "$W/meshes"
      (cd "$R/long_bone" && "$PY" geometri/uzun_kemik_geometri.py --kallus-boyu 1.7 --cikti "$m") > "$W/meshes/lb.log" 2>&1 || { L "mesh FAILED (meshes/lb.log)"; exit 1; }; fi
    "$R/long_bone/araclar/kosu_hazirla.sh" "$m" "$d" orijinal $flags > "$W/build_$c.log" 2>&1 || { L "build $c FAILED"; FAIL=$((FAIL+1)); continue; }
    log=kosu_log.txt; env=(OMP_NUM_THREADS=1)
  fi
  [ -n "$params" ] && { echo "$params" | tr ';' '\n' | sed 's/=/ /' | grep -v '^$' > "$d/params.txt"; }
  L "run $c (seed $seed)"
  (cd "$d" && env "${env[@]}" /usr/bin/time -f "%e s %M kB" -o time.txt ./mechanobio "$seed" > "$log" 2>&1 < /dev/null); e=$?
  L "  $(head -1 "$d/time.txt"), exit $e"
  [ $e = 0 ] || { L "FAIL $c: model exit $e (runs/$c/$log)"; FAIL=$((FAIL+1)); continue; }
  if [ "$MODE" = store ]; then
    mkdir -p "$G"
    (cd "$d" && find . -type f | sed 's|^\./||' | sort | while IFS= read -r f; do skip "$f" || md5sum "$f"; done) > "$G/$c.md5"
    rm -f "$G/$c".*.dat.csv; for f in "$d"/*.dat; do [ -f "$f" ] && "$PY" "$R/core/regression/dat_summary.py" store "$f" "$G/$c.$(basename "$f").csv"; done
    L "stored golden/$c.md5 ($(wc -l < "$G/$c.md5") files)"
  else
    [ -f "$G/$c.md5" ] || { L "FAIL $c: no golden/$c.md5"; FAIL=$((FAIL+1)); continue; }
    n_new="$(cd "$d" && find . -type f | sed 's|^\./||' | while IFS= read -r f; do skip "$f" || echo "$f"; done | wc -l)"
    if out="$("$R/core/regression/check_golden.sh" "$G/$c.md5" "$d" 2>&1)" && [ "$n_new" = "$(wc -l < "$G/$c.md5")" ]; then
      L "PASS $c ($n_new files)"
      echo "$out" | grep '^note ' | while IFS= read -r l; do L "  $l"; done
    else
      L "FAIL $c: $n_new output files now, $(wc -l < "$G/$c.md5") in the golden list"; echo "$out" | grep -v '^ok ' | while IFS= read -r l; do L "  $l"; done
      FAIL=$((FAIL+1))
    fi
  fi
done 3<<< "$CASES"
[ $N -gt 0 ] || { echo "STOP: no case selected"; exit 2; }
if [ "$MODE" = store ]; then
  { echo "# Golden outputs of core/src (core/regression/run_golden.sh store). md5 lists: golden/<case>.md5, paths"
    echo "# relative to the run folder; inputs copied into the run folder (mesh files) are listed too, except"
    echo "# mesh_summary.json (it holds the mesh folder's path)."
    echo "made: $(date "+%F %T %z")"
    echo "source: ${SG_GOLDEN_SOURCE:-unknown}"
    cat "$W/toolchain.txt"
    echo "cases (name | model | build flags | seed | params):"
    while IFS='|' read -r c rest; do [ -n "$c" ] && echo "  $c|$rest"; done <<< "$CASES"
    echo "build: core/build.sh (-O2 -std=c++17 -ffp-contract=off -w + the build flags), CalculiX 1 thread (SG_CCX_THREADS=1, OMP_NUM_THREADS=1)"
  } > "$G/MANIFEST.txt"
  L "wrote golden/MANIFEST.txt"
elif [ -f "$G/MANIFEST.txt" ]; then
  if ! diff <(grep -E '^(g\+\+|ccx|gmsh): ' "$G/MANIFEST.txt") "$W/toolchain.txt" > /dev/null; then
    L "note: the toolchain differs from golden/MANIFEST.txt; a mismatch can come from it, not from the model:"
    diff <(grep -E '^(g\+\+|ccx|gmsh): ' "$G/MANIFEST.txt") "$W/toolchain.txt" | grep '^[<>]' | while IFS= read -r l; do L "  $l"; done
  fi
fi
[ $FAIL = 0 ] && { L "golden $MODE: $N case(s) passed"; exit 0; }
L "golden $MODE: $FAIL of $N case(s) FAILED"; exit 1
