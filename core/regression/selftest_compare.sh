#!/bin/bash
# Self-test of compare_lib.sh and check_golden.sh on temporary folders (no model, no build). Usage: core/regression/selftest_compare.sh
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"; . "$HERE/compare_lib.sh"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
RES="$T/results.csv"; FAIL=0
mk() { # $1 dir; old/new with two outputs, a log and a clean exit
  mkdir -p "$1/old" "$1/new"
  for s in old new; do printf 'a,b\n1,2\n' > "$1/$s/statistics.csv"; printf 'xyz' > "$1/$s/zones.csv"
    echo "run $s $RANDOM" > "$1/$s/log.txt"; printf '1.0 s 100 kB\nexit 0\n' > "$1/$s/time.txt"; done
}
expect() { # $1 name, $2 expected (pass|fail), rest: compare args
  local name=$1 want=$2 got; shift 2
  if compare "$@"; then got=pass; else got=fail; fi
  if [ "$got" = "$want" ]; then echo "ok   $name ($got)"; else echo "FAIL $name: expected $want, got $got"; FAIL=1; fi
}
mk "$T/same";      expect "identical files pass"       pass same "$T/same/old" "$T/same/new"
mk "$T/byte";      printf 'xyZ' > "$T/byte/new/zones.csv"
                   expect "a changed byte fails"        fail byte "$T/byte/old" "$T/byte/new"
mk "$T/miss";      rm "$T/miss/new/zones.csv"
                   expect "a missing file fails"        fail miss "$T/miss/old" "$T/miss/new"
mk "$T/allow";     echo x > "$T/allow/new/params_used.txt"
                   expect "an allowed extra passes"     pass allow "$T/allow/old" "$T/allow/new" params_used.txt
mk "$T/full";      echo x > "$T/full/new/params_full.txt"
                   expect "params_full.txt is always allowed" pass full "$T/full/old" "$T/full/new"
mk "$T/extra";     echo x > "$T/extra/new/surprise.csv"
                   expect "an unexpected extra fails"   fail extra "$T/extra/old" "$T/extra/new" params_used.txt
mk "$T/exit";      printf 'Command exited with non-zero status 3\n1.0 s 100 kB\nexit 3\n' > "$T/exit/new/time.txt"
                   expect "a nonzero exit fails"        fail exit "$T/exit/old" "$T/exit/new"
mk "$T/noexit";    rm "$T/noexit/old/time.txt"
                   expect "no recorded exit fails"      fail noexit "$T/noexit/old" "$T/noexit/new"
mk "$T/skipped";   echo other > "$T/skipped/new/log.txt"
                   expect "skipped logs may differ"     pass skipped "$T/skipped/old" "$T/skipped/new"
# check_golden.sh: a .dat may differ in the last digit, nothing else may (dat_summary.py)
gold() { # $1 name, $2 expected (pass|fail)
  local got; if "$HERE/check_golden.sh" "$T/g/case.md5" "$T/g/run" > /dev/null 2>&1; then got=pass; else got=fail; fi
  if [ "$got" = "$2" ]; then echo "ok   $1 ($got)"; else echo "FAIL $1: expected $2, got $got"; FAIL=1; fi
}
dat() { printf '\n strains (elem, integ.pnt.,exx) for set E and time  0.1000000E+01\n\n 1 1 %s\n 1 2 -2.000000E-03\n' "$1" > "$T/g/run/job.dat"; for i in {1..500}; do echo " 2 $i  1.500000E-03"; done >> "$T/g/run/job.dat"; }
mkdir -p "$T/g/run"; dat 1.000001E-03; echo 1,2 > "$T/g/run/out.csv"; (cd "$T/g/run" && md5sum job.dat out.csv) > "$T/g/case.md5"
gold "golden: identical files pass" pass
dat 1.000002E-03; gold "golden: a .dat without a stored summary fails" fail
dat 1.000001E-03; python3 "$HERE/dat_summary.py" store "$T/g/run/job.dat" "$T/g/case.job.dat.csv"
dat 1.000000E-03; gold "golden: a .dat that differs by 1e-9 passes" pass
dat 1.001001E-03; gold "golden: a .dat that differs by 1e-6 fails" fail
dat 1.000000E-03; echo 1,3 > "$T/g/run/out.csv"; gold "golden: another file that differs fails" fail
[ $FAIL = 0 ] && echo "selftest_compare: all passed" || echo "selftest_compare: FAILED"
exit $FAIL
