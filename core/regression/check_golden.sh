#!/bin/bash
# Check run outputs against stored md5 sums. Usage: core/regression/check_golden.sh <golden_list> <run_dir>
# <golden_list> holds lines "<md5>  <file>" (md5sum format, paths relative to <run_dir>); every named file must
# exist and match. Without arguments it checks every core/regression/golden/<case>.md5 against
# $GOLDEN_RUNS/<case> (default ./runs) and skips with exit 0 when the golden folder does not exist.
set -u
SELF="$(cd "$(dirname "$0")" && pwd)/$(basename "$0")"
one() { # $1 list, $2 dir
  [ -d "$2" ] || { echo "FAIL $1: no run folder $2"; return 1; }
  [ -s "$1" ] || { echo "FAIL $1: empty or missing list"; return 1; }
  # --strict: a malformed line fails instead of being skipped with a warning
  local out bad f sum; out="$(cd "$2" && md5sum --quiet --strict -c "$1" 2>&1)" && { echo "ok   $(basename "$1")"; return 0; }
  # A CalculiX .dat may differ in the last digit between two builds of one CalculiX version: if only .dat files differ,
  # and each one agrees with its stored summary (dat_summary.py), the case passes with a note. No other file may differ.
  bad="$(grep -v '^md5sum: WARNING' <<< "$out")"
  while IFS= read -r f; do
    case "$f" in *.dat": FAILED") f="${f%: FAILED}" ;; *) echo "$out"; return 1 ;; esac
    sum="${1%.md5}.$f.csv"; [ -f "$sum" ] || { echo "$out"; return 1; }
    if f="$f: $(python3 "$(dirname "$SELF")/dat_summary.py" check "$2/$f" "$sum")"; then echo "note $f"; else echo "$out"; echo "$f"; return 1; fi
  done <<< "$bad"
  echo "ok   $(basename "$1") (the .dat differs in bytes only)"
}
if [ $# -ge 2 ]; then L="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"; one "$L" "$2"; exit $?; fi
G="$(cd "$(dirname "$0")" && pwd)/golden"; RUNS="${GOLDEN_RUNS:-runs}"
[ -d "$G" ] || { echo "no golden folder ($G): nothing to check"; exit 0; }
FAIL=0; N=0
for l in "$G"/*.md5; do [ -f "$l" ] || continue; N=$((N+1)); one "$l" "$RUNS/$(basename "$l" .md5)" || FAIL=$((FAIL+1)); done
echo "check_golden: $N list(s), $FAIL failed"; [ $FAIL = 0 ]
