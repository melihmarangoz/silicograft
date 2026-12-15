#!/bin/bash
# Build and run the core unit tests (no mesh, no CalculiX): the signal solver, the stage-B and stage-C solver uses, the stage-D
# repair-factor arithmetic, the stage-E clot term, then the parameter reader
# (test_params.py: params.def against the hand-written reader kept in reference_reader/, snapshots, round trip of
# params_full.txt; needs g++ and python3). Usage: core/tests/run_tests.sh
set -e
T="$(cd "$(dirname "$0")" && pwd)"
OUT="${TMPDIR:-/tmp}/sg_test_signal_solver"
g++ -O2 -std=c++17 -Wall "$T/test_signal_solver.cpp" "$T/../src/Signal_solver.cpp" -o "$OUT"
"$OUT"
g++ -O2 -std=c++17 -Wall "$T/test_stageB.cpp" "$T/../src/Signal_solver.cpp" -o "$OUT"_b
"$OUT"_b
g++ -O2 -std=c++17 -Wall "$T/test_stageC.cpp" "$T/../src/Signal_solver.cpp" -o "$OUT"_c
"$OUT"_c
g++ -O2 -std=c++17 -Wall "$T/test_stageD.cpp" "$T/../src/Signal_solver.cpp" -o "$OUT"_d
"$OUT"_d
g++ -O2 -std=c++17 -Wall "$T/test_stageE.cpp" "$T/../src/Signal_solver.cpp" -o "$OUT"_e
"$OUT"_e
python3 "$T/test_params.py"
python3 "$T/../tools/gen_params_doc.py" --check
