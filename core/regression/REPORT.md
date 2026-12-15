# Regression report: shared core vs the old copies (2026-11-25)

Script: `core/regression/run_regression.sh`. Every output file of the old binary (`long_bone/src` or `dental/src`) was compared with `cmp` against the new `core/src` binary, same inputs and seeds.

| Case | Files | Result |
|---|---|---|
| Hong m3b: empty, beta-TCP graded, FE on (dental) | 187-188 each | identical, and identical to the committed m3b outputs |
| L2a mechanostat + FE | 289 | identical |
| Milestone-1 baseline, upstream counting, Claes sign builds | 187 each | identical |
| Long bone, seed 12345, 20 days, CalculiX 1 thread | 39 | identical |
| Long bone, seed 12345, 360 days, CalculiX 1 thread | 413 | identical |
| Long bone, seed 12345, 20 days, CalculiX 8 threads | 39 | 29 differ |

The new binary also writes `params_used.txt` for the long bone (not in the old one). The 8-thread differences are not from the merge: CalculiX 2.21 at 8 threads does not repeat even when the old binary runs twice. At 1 thread it repeats exactly, so all comparisons use `OMP_NUM_THREADS=1`.

Not exercised: mask-based dental models, implants, `bc_file`, L2b options, the bonded plate and the Claes sign in the long bone.

## Energy per run (one machine, long bone 60 days, one run at a time)

The machine reports its power about once a minute, so each run has 3-8 readings. Baseline before the first run: 35.7 W. Details: `energy/table.md`.

| CalculiX threads | Wall time (s) | Energy (Wh) | Above baseline (Wh) |
|---|---|---|---|
| 1 | 597 | 9.63 | 3.71 |
| 8 | 305 | 6.46 | 3.44 |
| 16 | 281 | 6.04 | 3.26 |
| 24 | 282 | 6.16 | 3.37 |

16 threads is best, but 8 is close: most of a run is single-threaded C++ outside CalculiX.
