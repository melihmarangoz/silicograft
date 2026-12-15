#!/bin/bash
# Extra regression of the shared core (core/src) against the frozen legacy copies (dental/src, long_bone/src), for
# the options the 2026-11-25 regression (run_regression.sh, REPORT.md) did not exercise:
#   dental   models from masks (SG_INIT_DECIDES, a zone map with named zones, graft_mask.raw, a tooth),
#            implants (implant_mask.raw, in the dog socket and in a mask model),
#            bc_file / bc_file2 load steps (dog socket and mask model), the L2b options (vessel_mode, vessel_msc,
#            vessel_guides, wall_supply, ts_ratio, time_scale, primary_output), and one biology-only case with the
#            remaining runtime options (cover_source, tcp_delay*, tcp_k2, matrix_day, granule_pattern, ...)
#   long bone  the bonded plate (mesh with --plak-bagli) and the Claes sign (-DCLAES_HEIGELE_BASMA_POZITIF)
# Same pattern as run_regression.sh: an old binary (SG_CORE=0) and a new one (SG_CORE=1) built through the run
# scripts, the same inputs, seeds and one CalculiX thread, then cmp of every output file. Unlike run_regression.sh it
# fails loudly: it exits 1 on a mesh or build failure, a model exit other than 0, a run that stops before its last
# day, a file that differs, a file missing on one side, or a file on one side only. Files the new binary writes
# and the legacy one does not are accepted and named in results.csv (only_in_new_allowed): params_full.txt in every
# case (2026-11-28) and params_used.txt on the long-bone side (REPORT.md). Since 2026-11-29 a dental params_used.txt
# must be byte-identical (the core leaves out the default "fe_every 3"). <work_dir>/done is written only when every
# selected case passed.
#
# Usage: core/regression/run_regression_extra.sh <repo> <work_dir> [dental|long_bone|all] [case ...]
#   The old side is built from LEGACY_REPO (default <repo>): since 2026-11-29 the legacy copies exist only in the
#   commit 460bb35, so from a later commit set LEGACY_REPO to a checkout of that commit (core/regression/README.md).
#   <work_dir> must be new or empty: nothing is reused from an earlier run. Case names (see the two lists below)
#   restrict the run to those cases and the meshes and builds they need.
# Needs g++, ccx (CalculiX 2.21, as in REPORT.md), cmp and /usr/bin/time on PATH, and PY (default ~/venv/bin/python)
# with numpy, gmsh and meshio; the mask cases also need nibabel and scipy (dental/geometry/socket_from_masks.py).
# Load: at most two model runs at once (old and new of one case), CalculiX on 1 thread, LB_DAYS long-bone days
# (default 20). Expected time on 32 threads: dental about 7 min (7 cases: biology-only
# 2-6 s, with FE 20-150 s; the three mask cases took 6 s, 79 s and ~150 s on a laptop with CalculiX 2.17), long
# bone about 8 min (2 meshes, 4 builds, 2 cases of ~190 s each); about 15 min in all.
# Writes <work_dir>/progress.log, <work_dir>/results.csv (case,file,result) and <work_dir>/failures.txt.
set -u
[ $# -ge 2 ] || { echo "usage: $0 <repo> <work_dir> [dental|long_bone|all] [case ...]"; exit 2; }
R="$(cd "$1" && pwd)"; W="$2"; WHAT="${3:-all}"; shift 2; [ $# -gt 0 ] && shift; ONLY="$*"
case "$WHAT" in dental|long_bone|all) ;; *) echo "STOP: unknown part '$WHAT' (dental, long_bone or all)"; exit 2 ;; esac
PY="${PY:-$HOME/venv/bin/python}"; LB_DAYS="${LB_DAYS:-20}"
LR="$(cd "${LEGACY_REPO:-$R}" && pwd)"
if { [ "$WHAT" != long_bone ] && [ ! -d "$LR/dental/src" ]; } || { [ "$WHAT" != dental ] && [ ! -d "$LR/long_bone/src" ]; }; then
  echo "STOP: no legacy copies in $LR; set LEGACY_REPO to a checkout that has them (core/regression/README.md)"; exit 2
fi
FX="$R/core/regression/fixtures"
if [ -e "$W" ] && [ -n "$(ls -A "$W" 2>/dev/null)" ]; then echo "STOP: $W is not empty; use a new work dir"; exit 2; fi

# ---- case lists. dental: name | build | seed | days run | input files from fixtures/ (comma separated) | params
# (k=v;k=v). Builds: dog56 (Hong dog socket, as run_regression.sh), implant56 (dog socket + implant_mask.raw),
# mask56 (two sockets from the
# synthetic label volume, s2 grafted), maskimplant56 (mask56 + an implant in socket s1, the setting bc_file and
# implants are made for: dental/tools/submodel_bc.py). All are the stock 56-iteration build; "days run" is the
# run's iterations.
DENTAL_CASES=$(cat <<'LIST'
mask_graft_bio|mask56|1|56||force_stimulus=2;raw_daily=1;late_factor=0.25;activity_days=15;granule_fraction=0.5;tcp_k=0.031;tcp_lag=6;tcp_diff_mult=0.1;tcp_inhibit_days=1000;tcp_inhibit_graded=1;tcp_inhibit_prolif=1
mask_implant_bc_fe|maskimplant56|4|56|bc_two_steps.inp,bc_one_step.inp|bc_file=bc_two_steps.inp;bc_file2=bc_one_step.inp;bc_switch_day=27;stimulus_mode=1;lower_window=0;raw_daily=1;late_factor=0.25;activity_days=15
mask_graft_fe|mask56|3|56||stimulus_mode=1;lower_window=0;raw_daily=1;late_factor=0.25;activity_days=15;granule_fraction=0.5;tcp_k=0.031;tcp_lag=6;tcp_diff_mult=0.1;tcp_inhibit_days=1000;tcp_inhibit_graded=1;tcp_inhibit_prolif=1
dog_l2b_wall_fe|dog56|5|56||raw_daily=1;stimulus_mode=1;lower_window=0;activity_days=15;late_factor=0.25;remodel_rate=0;turnover_mode=1;woven_turnover=0.04;turnover_day=25;lamellar_frac=0.2;vessel_mode=1;vessel_speed=0.3;vessel_lag=4;vessel_msc=0.05;vessel_guides=1;wall_supply=0.02;wall_supply_decay=0.03;ts_ratio=1.5;primary_output=1
dog_implant_fe|implant56|1|56||raw_daily=1;stimulus_mode=1;lower_window=0;farfield_strain=0.0003;late_factor=0.25;activity_days=15;granule_fraction=0.3;tcp_k=0.031;tcp_lag=6;tcp_diff_mult=0.1;tcp_inhibit_days=1000;tcp_inhibit_graded=1;tcp_inhibit_prolif=1
dog_bc_steps_fe|dog56|2|56|bc_two_steps.inp,bc_one_step.inp|bc_file=bc_two_steps.inp;bc_file2=bc_one_step.inp;bc_switch_day=27;stimulus_mode=1;raw_daily=1;late_factor=0.25;activity_days=15
dog_options_bio|dog56|7|56||force_stimulus=2;raw_daily=0;cover_source=1;matrix_day=20;remodel_rate=0.03;remodel_day=14;granule_fraction=0.45;granule_dmin=0.4;granule_dmax=0.9;granule_overlap=0.2;granule_pattern=7;tcp_k=0.02;tcp_lag=4;tcp_guide_day=3;tcp_late_mult=1.5;tcp_diff_mult=0.5;tcp_inhibit_days=30;tcp_inhibit_graded=0;tcp_inhibit_prolif=0;tcp_delay=5;tcp_delay_all=0;tcp_delay_activity=0;tcp_wall_exempt=1;tcp_k2=0.01;tcp_k_switch=20;time_scale=1.5;lining_voxels=3;seed_fraction=0.25;rate_msc_prolif=1.2;rate_ob_prolif=0.8;rate_msc_diff=1.1;msc_jumps=5;msc_maturation=5;turnover_mode=1;marrow_refill=0.01;bone_setpoint=0.5;setpoint_rate=0.05
LIST
)
# long bone: name | mesh (bagli = bonded plate, bagsiz = unbonded) | sign (orijinal|claes) | seed
LB_CASES=$(cat <<'LIST'
lb_bagli_orijinal_t12345|bagli|orijinal|12345
lb_bagsiz_claes_t12345|bagsiz|claes|12345
LIST
)

want() { [ -z "$ONLY" ] && return 0; case " $ONLY " in *" $1 "*) return 0 ;; esac; return 1; }
selected() { # $1 case list: the selected lines
  while IFS='|' read -r c rest; do [ -n "$c" ] && want "$c" && echo "$c|$rest"; done <<< "$1"
}
D_SEL=""; LB_SEL=""
[ "$WHAT" = long_bone ] || D_SEL="$(selected "$DENTAL_CASES")"
[ "$WHAT" = dental ] || LB_SEL="$(selected "$LB_CASES")"
for c in $ONLY; do
  printf '%s\n%s\n' "$D_SEL" "$LB_SEL" | cut -d'|' -f1 | grep -qx -- "$c" || { echo "STOP: no case '$c' in part $WHAT"; exit 2; }
done
[ -n "$D_SEL$LB_SEL" ] || { echo "STOP: no case selected"; exit 2; }

# ---- tools first, so a missing one stops before any build
for t in g++ cmp; do command -v "$t" > /dev/null || { echo "STOP: $t not on PATH"; exit 2; }; done
[ -x /usr/bin/time ] || { echo "STOP: /usr/bin/time missing (apt install time)"; exit 2; }
if [ -n "$D_SEL" ]; then command -v ccx > /dev/null || { echo "STOP: ccx not on PATH"; exit 2; }; fi
if [ -n "$LB_SEL" ]; then # the long-bone run.sh puts ~/opt/calculix first (ortam.sh)
  ( . "$R/long_bone/araclar/ortam.sh" 2> /dev/null; command -v ccx > /dev/null ) || { echo "STOP: ccx not found for the long bone"; exit 2; }
fi
MODS="numpy, gmsh, meshio"; echo "$D_SEL" | cut -d'|' -f2 | grep -q '^mask' && MODS="$MODS, nibabel, scipy.ndimage"
"$PY" -c "import $MODS" 2> /dev/null || { echo "STOP: $PY cannot import $MODS (pip install them into that venv)"; exit 2; }
mkdir -p "$W/meshes" "$W/builds" "$W/runs"; W="$(cd "$W" && pwd)"
L() { echo "[$(date '+%F %T')] $*" | tee -a "$W/progress.log"; }
RES="$W/results.csv"; echo "case,file,result" > "$RES"; : > "$W/failures.txt"
NPASS=0
fail() { L "FAIL: $*" >&2; echo "$*" >> "$W/failures.txt"; }   # also from subshells: failures.txt is the count
L "extra regression of $R, part $WHAT${ONLY:+, cases $ONLY}"
"$R/core/build.sh" --record core/src | grep -E '^(commit|compiler|ccx):' | while IFS= read -r l; do L "  $l"; done

# ---- meshes (made once, on first use)
mesh() { # $1 mesh name -> its folder on stdout; returns 1 if it could not be made
  local m="$W/meshes/$1" ok=1 d
  [ -e "$m.ok" ] && { echo "$m"; return 0; }
  [ -e "$m.failed" ] && return 1
  L "mesh $1" >&2
  case "$1" in
    dog) "$PY" "$R/dental/geometry/socket_geometry.py" --out "$m" ;;
    dog_implant) d="$(mesh dog)" && cp -a "$d" "$m" && "$PY" "$FX/make_implant_mask.py" "$m" ;;
    mask) "$PY" "$FX/make_mask_labels.py" "$m.in" && "$PY" "$R/dental/geometry/socket_from_masks.py" --labels "$m.in/labels.nii.gz" \
             --sockets "$m.in/sockets.json" --graft s2 --block-margin 2 --out "$m" ;;
    mask_implant) d="$(mesh mask)" && cp -a "$d" "$m" && "$PY" "$FX/make_implant_mask.py" "$m" --axis 5 6 --top 10 --length 5 ;;
    lb_bagsiz) (cd "$R/long_bone" && "$PY" geometri/uzun_kemik_geometri.py --kallus-boyu 1.7 --cikti "$m") ;;
    lb_bagli) (cd "$R/long_bone" && "$PY" geometri/uzun_kemik_geometri.py --kallus-boyu 1.7 --plak-bagli --cikti "$m") ;;
    *) echo "unknown mesh $1"; false ;;
  esac > "$W/meshes/$1.log" 2>&1 < /dev/null || ok=0
  if [ $ok = 1 ] && { [ -f "$m/model_info.h" ] || [ -f "$m/model_bilgi.h" ]; }; then touch "$m.ok"; echo "$m"; return 0; fi
  touch "$m.failed"; fail "mesh $1 (see meshes/$1.log)"; return 1
}

# ---- builds (old and new side), made once: build folder on stdout, returns 1 on failure
TREE_OLD_D="legacy dental/src"; TREE_OLD_LB="legacy long_bone/src"; TREE_NEW="core/src"
tree_ok() { # $1 build folder, $2 expected tree (its record must name the tree the side asked for)
  grep -qx "tree: $2" "$1/build_info.txt" 2> /dev/null || grep -qx "tree: $2" "$1/derleme_bilgisi.txt" 2> /dev/null
}
dental_build() { # $1 build name, $2 side (old|new)
  local b="$1" s="$2" d="$W/builds/${1}_${2}" m core=1 tree="$TREE_NEW"
  [ -e "$d.ok" ] && { echo "$d"; return 0; }
  [ -e "$d.failed" ] && return 1
  case "$b" in dog56) m=dog ;; implant56) m=dog_implant ;; mask56) m=mask ;; maskimplant56) m=mask_implant ;;
    *) fail "unknown build $b"; touch "$d.failed"; return 1 ;; esac
  [ "$s" = old ] && { core=0; tree="$TREE_OLD_D"; }
  m="$(mesh "$m")" || { touch "$d.failed"; return 1; }
  L "build $b ($s)" >&2
  if SG_CORE=$core SG_SOURCE=regression "$([ $s = new ] && echo "$R" || echo "$LR")/dental/tools/prepare_run.sh" "$m" "$d" > "$d.log" 2>&1 < /dev/null \
     && [ -x "$d/mechanobio" ] && tree_ok "$d" "$tree"; then touch "$d.ok"; echo "$d"; return 0; fi
  touch "$d.failed"; fail "build $b $s (see builds/${1}_${2}.log)"; return 1
}

# ---- comparison: every file of both sides, recursively; $4 = files allowed on the new side only
skip() { case "$(basename "$1")" in mechanobio|build_info.txt|derleme_bilgisi.txt|log.txt|kosu_log.txt|ccx_log.txt|time.txt|params.txt|run.sh|ortam.sh) return 0 ;; esac; return 1; }
compare() { # $1 case, $2 old dir, $3 new dir, $4 allowed extras (space separated); returns the number of problems
  local c="$1" o="$2" n="$3" extra=" ${4:-} " f same=0 bad=0
  while IFS= read -r f; do
    skip "$f" && continue
    if [ ! -f "$n/$f" ]; then echo "$c,$f,missing_in_new" >> "$RES"; bad=$((bad+1))
    elif cmp -s "$o/$f" "$n/$f"; then echo "$c,$f,identical" >> "$RES"; same=$((same+1))
    else echo "$c,$f,DIFFERS" >> "$RES"; bad=$((bad+1)); fi
  done < <(cd "$o" && find . -type f | sed 's|^\./||' | sort)
  while IFS= read -r f; do
    skip "$f" && continue
    [ -f "$o/$f" ] && continue
    case "$extra" in *" $f "*) echo "$c,$f,only_in_new_allowed" >> "$RES" ;; *) echo "$c,$f,ONLY_IN_NEW" >> "$RES"; bad=$((bad+1)) ;; esac
  done < <(cd "$n" && find . -type f | sed 's|^\./||' | sort)
  [ "$same" -gt 0 ] || { echo "$c,-,NOTHING_COMPARED" >> "$RES"; bad=$((bad+1)); }
  L "compare $c: $same identical, $bad differ, missing or unexpected"
  return $((bad > 255 ? 255 : bad))
}
last_day() { # $1 statistics file -> number of iterations it holds (last iteration + 1), or "none"
  local t; t="$(tail -n 1 "$1" 2> /dev/null | cut -d, -f1)"
  case "$t" in ''|*[!0-9]*) echo none ;; *) echo $((t + 1)) ;; esac
}
run_pair() { # $1 case dir, $2 seed, $3 log name, $4 env (k=v ...): runs old and new in parallel, returns problems
  local d="$1" seed="$2" log="$3" s p bad=0; local -a vars; read -r -a vars <<< "$4"
  local -A pid
  for s in old new; do
    ( cd "$d/$s" && env "${vars[@]}" /usr/bin/time -f "%e s %M kB" -o time.txt ./mechanobio "$seed" > "$log" 2>&1 < /dev/null ) &
    pid[$s]=$!
  done
  for s in old new; do
    wait "${pid[$s]}"; p=$?
    [ "$p" -eq 0 ] || { fail "$(basename "$d") $s: model exit $p (see runs/$(basename "$d")/$s/$log)"; bad=$((bad+1)); }
  done
  L "  old: $(tr '\n' ' ' < "$d/old/time.txt" 2> /dev/null) new: $(tr '\n' ' ' < "$d/new/time.txt" 2> /dev/null)"
  return $bad
}
check_days() { # $1 case, $2 case dir, $3 statistics file name, $4 expected iterations; returns problems
  local s n bad=0
  for s in old new; do
    n="$(last_day "$2/$s/$3")"
    [ "$n" = "$4" ] || { fail "$1 $s: $3 ends after $n iterations, expected $4"; bad=$((bad+1)); }
  done
  return $bad
}
finish_case() { # $1 case, $2 case dir, $3 problems
  if [ "$3" -eq 0 ]; then touch "$2/done"; NPASS=$((NPASS+1)); L "PASS $1"; else fail "$1: $3 problem(s), see results.csv"; fi
}

# ---- dental cases
if [ -n "$D_SEL" ]; then
  while IFS='|' read -r c b seed days inputs params <&3; do
    [ -z "$c" ] && continue
    bo="$(dental_build "$b" old)" && bn="$(dental_build "$b" new)" || { fail "$c: no build $b"; continue; }
    d="$W/runs/$c"; mkdir -p "$d"
    for s in old new; do
      mkdir -p "$d/$s"; cp -a "$([ $s = old ] && echo "$bo" || echo "$bn")/." "$d/$s/"
      for f in ${inputs//,/ }; do cp "$FX/$f" "$d/$s/"; done
      echo "$params" | tr ';' '\n' | sed 's/=/ /' | grep -v '^$' > "$d/$s/params.txt"
    done
    L "run $c (build $b, seed $seed, $days days): old and new in parallel"
    run_pair "$d" "$seed" log.txt "SG_CCX_THREADS=1 OMP_NUM_THREADS=1"; bad=$?
    check_days "$c" "$d" statistics.csv "$days"; bad=$((bad + $?))
    compare "$c" "$d/old" "$d/new" "params_full.txt"; bad=$((bad + $?))
    finish_case "$c" "$d" "$bad"
  done 3<<< "$D_SEL"
  L "dental part done"
fi

# ---- long-bone cases (the run folder is the build folder, as in run_regression.sh)
if [ -n "$LB_SEL" ]; then
  while IFS='|' read -r c mk sign seed <&3; do
    [ -z "$c" ] && continue
    c="${c}_d${LB_DAYS}_omp1"; d="$W/runs/$c"; mkdir -p "$d"
    m="$(mesh "lb_$mk")" || { fail "$c: no mesh lb_$mk"; continue; }
    ok=1
    for s in old new; do
      L "build $c ($s)"
      SG_CORE=$([ $s = new ] && echo 1 || echo 0) "$([ $s = new ] && echo "$R" || echo "$LR")/long_bone/araclar/kosu_hazirla.sh" "$m" "$d/$s" "$sign" \
        -DNUMBER_ITERATIONS_OVERRIDE="$LB_DAYS" > "$d/build_$s.log" 2>&1 < /dev/null
      tree="$([ $s = new ] && echo "$TREE_NEW" || echo "$TREE_OLD_LB")"
      [ -x "$d/$s/mechanobio" ] && tree_ok "$d/$s" "$tree" || { fail "$c: build $s (see runs/$c/build_$s.log)"; ok=0; }
    done
    [ $ok = 1 ] || continue
    L "run $c: old and new in parallel, OMP_NUM_THREADS=1 each"
    run_pair "$d" "$seed" kosu_log.txt "OMP_NUM_THREADS=1"; bad=$?
    check_days "$c" "$d" istatistik.csv "$LB_DAYS"; bad=$((bad + $?))
    compare "$c" "$d/old" "$d/new" "params_used.txt params_full.txt"; bad=$((bad + $?))
    finish_case "$c" "$d" "$bad"
  done 3<<< "$LB_SEL"
  L "long-bone part done"
fi

NFAIL="$(grep -c . "$W/failures.txt")"
if [ "$NFAIL" -eq 0 ]; then
  touch "$W/done"; L "ALL PASSED: $NPASS case(s) identical ($WHAT)"; exit 0
fi
L "FAILED: $NFAIL failure line(s), $NPASS case(s) passed; see $W/failures.txt and results.csv"; exit 1
