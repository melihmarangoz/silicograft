#!/bin/bash
# Shared comparison helpers for the regression scripts (sourced, not run).
# compare <case> <old_dir> <new_dir> [allowed_only_in_new...]
#   Appends one line per file to $RES (case,file,result) and returns nonzero when anything failed:
#   a file DIFFERS, is missing_in_new, is only_in_new without being allowed (the arguments and
#   ALWAYS_ALLOWED_NEW), or the model exit recorded in
#   time.txt ("exit N", written by the run scripts) is nonzero on either side (result EXIT_NONZERO).
# Needs RES (results csv); uses L (logger) when it is defined.

# files that are not model outputs: the binary, build notes, logs with timings or translated messages
skip() { case "$1" in mechanobio|build_info.txt|derleme_bilgisi.txt|log.txt|kosu_log.txt|ccx_log.txt|time.txt|params.txt|run.sh|ortam.sh) return 0;; esac; return 1; }

# files every new (core/src) run writes and the legacy copies never do: params_full.txt (every key, 2026-11-28,
# core/PARAMETERS.md), allowed on the new side only in every case of both models
ALWAYS_ALLOWED_NEW="params_full.txt"

# exit code recorded by "echo exit $? >> time.txt"; prints it (missing file or line = 255)
recorded_exit() { local e; e=$(grep -E '^exit [0-9]+$' "$1/time.txt" 2>/dev/null | tail -n1 | cut -d' ' -f2); echo "${e:-255}"; }

compare() {
  local c=$1 o=$2 n=$3 nf=0 nd=0 f a side e; shift 3
  for side in old new; do
    local d; [ $side = old ] && d=$o || d=$n
    e=$(recorded_exit "$d")
    if [ "$e" != 0 ]; then echo "$c,time.txt($side),EXIT_NONZERO($e)" >> "$RES"; nd=$((nd+1)); fi
  done
  for f in $(cd "$o" && ls -1); do
    [ -f "$o/$f" ] || continue
    skip "$f" && continue
    if [ ! -f "$n/$f" ]; then echo "$c,$f,missing_in_new" >> "$RES"; nd=$((nd+1)); continue; fi
    if cmp -s "$o/$f" "$n/$f"; then echo "$c,$f,identical" >> "$RES"; nf=$((nf+1));
    else echo "$c,$f,DIFFERS" >> "$RES"; nd=$((nd+1)); fi
  done
  for f in $(cd "$n" && ls -1); do
    [ -f "$n/$f" ] || continue
    skip "$f" && continue
    [ -f "$o/$f" ] && continue
    local ok=0; for a in $ALWAYS_ALLOWED_NEW "$@"; do [ "$f" = "$a" ] && ok=1; done
    if [ $ok = 1 ]; then echo "$c,$f,only_in_new_allowed" >> "$RES";
    else echo "$c,$f,only_in_new" >> "$RES"; nd=$((nd+1)); fi
  done
  if declare -F L > /dev/null; then L "compare $c: $nf identical, $nd failed (differ, missing, unexpected or nonzero exit)"; fi
  [ $nd = 0 ]
}
