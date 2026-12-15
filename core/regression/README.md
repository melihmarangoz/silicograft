# core/regression: checks of the model binary

There is one model tree, `core/src`. The older copies `dental/src` and `long_bone/src` were removed on 2026-11-29,
after the last regression against them passed (`core/README.md`, "Regression"). In this repository the last commit that
has them is `460bb35`. Its `dental/src` is a little older than the copy used on 2026-11-29: it has no L2b options
(vascular switches), so the L2b case of the extra regression cannot be repeated from it.

## Day to day and in CI: goldens

```bash
core/regression/run_golden.sh <repo> <work_dir>            # build, run, compare; exit 1 if any file differs
```

Three short cases (dental biology only, dental with FE, long bone 20 days) are run with the current `core/src` and
compared by md5 with `golden/<case>.md5`. `golden/MANIFEST.txt` records the cases (build flags, seed, parameters),
the g++, CalculiX and gmsh versions and the commit the goldens were made from. A different compiler, CalculiX or
gmsh can change outputs without any change in the model; the script then says that the toolchain differs.
`check_golden.sh <list.md5> <run_dir>` checks one run folder against one list.

A change that is meant to change outputs needs new goldens: `run_golden.sh <repo> <work_dir> store`, then commit
`golden/` with the reason. A change that is not meant to change outputs must pass `run_golden.sh` unchanged.

Other checks: `selftest_compare.sh` (the comparison helpers of `compare_lib.sh`), `roundtrip_params_full.sh <repo>
<work_dir>` (a run started from another run's `params_full.txt` gives the same files), `core/tests/run_tests.sh`
(signal solver, parameter table).

### Machines

The md5 check is exact, so it only works when every machine makes the same binary and the same FE result. On 2026-12-15
the first CI run failed in `dental_fe` (103 files) and `long_bone` (25 files), with the same g++ 15.2, CalculiX 2.21 and
gmsh 4.15.2 as in `golden/MANIFEST.txt`. The cause was measured:

- **The compiler target.** The CI image uses the `amd64v3` packages of Ubuntu, and its g++ compiles for `x86-64-v3` by
  default. That target has fused multiply-add (FMA), and g++ then joins `a * b + c` into one operation with one rounding.
  The g++ of the golden run compiles for plain `x86-64`, without FMA.
- **Where it starts.** In the model code, not in the FE: the mesh files and the first load steps were identical. In the long
  bone it is the test of a lattice point that lies on an element face (`Plane_intersection.cpp`,
  `Lattice_point_in_element.cpp`): 31,637 of 52 million lattice points differ before the first load step. In `dental_fe` it
  is one rate (`Rule_utils.cpp`, the granule share of an element) that changes in the last bit. One changed cell then
  shifts the random numbers, and every later file differs.
- **How large it is.** In `dental_fe` at day 56 the socket has 22,997 bone points instead of 22,887. Another seed changes
  more: seeds 2 and 3 give 22,531 and 22,380.
- **The fix.** `core/build.sh` passes `-ffp-contract=off`. On plain `x86-64` the binary stays the same byte for byte, so
  the stored sums and the runs made with such a build stay valid. With it, a build for `x86-64-v3` gives the stored sums
  too.
- **CalculiX itself, a much smaller effect.** The `amd64v3` package of CalculiX 2.21 gives the same `socket.dat` as the plain
  `x86-64` one in `dental_fe`. In the last `without_scaffold.dat` of the long bone 408 of 1.2 million printed values differ, by
  1e-9 at most (the largest strain is 2.6e-2). No stimulus and no other file changes.

So every file of the model is still compared byte for byte. Only a CalculiX `.dat` that differs from its sum gets a second
check: `dat_summary.py` compares it with the stored `golden/<case>.<file>.csv` (per table and column: number of values,
minimum, maximum, sums). The limits are 2e-9 for minimum and maximum, twice the measured difference, and 1e-8
(relative) for the sums, where 1.4e-10 was measured. The check prints a note when it uses this. All numbers hold for
CalculiX 2.21 on 1 thread; another version or thread count can change more (`REPORT.md`).

## Old against new: the legacy regression

`run_regression.sh` (the 2026-11-25 cases) and `run_regression_extra.sh` (masks, implants, `bc_file`, L2b, bonded
plate, Claes sign) build an old binary from the legacy copies (`SG_CORE=0`) and a new one from `core/src`
(`SG_CORE=1`), run both with the same inputs and seeds, and compare every file with `cmp`. Both exit 1 on any
difference. The old side is built from `LEGACY_REPO` (default: `<repo>` itself), so after the removal:

```bash
git worktree add /tmp/sg-legacy 460bb35                 # a checkout that still has dental/src, long_bone/src
LEGACY_REPO=/tmp/sg-legacy core/regression/run_regression.sh "$PWD" ~/reg all
LEGACY_REPO=/tmp/sg-legacy core/regression/run_regression_extra.sh "$PWD" ~/sgx all
```

Run the scripts of the current checkout: they know the files the current core writes and the legacy copy does not
(`params_full.txt`; `params_used.txt` for the long bone). The comparison has not been repeated from `460bb35`.
On a fresh Ubuntu machine: `core/tools/setup_tools.sh`, plus `~/venv/bin/pip install nibabel scipy` for the mask cases;
CalculiX on 1 thread (more threads are not repeatable bit for bit, `REPORT.md`).

`SG_CORE=0` in `dental/tools/prepare_run.sh` and `long_bone/araclar/kosu_hazirla.sh` now stops with a message
unless the checkout has the legacy tree.

## Other files

`REPORT.md`: the 2026-11-25 regression. `ccx_repeat.sh`: is CalculiX repeatable at a thread
count. `energy_test.sh`, `energy_table.py`, `energy/`: energy per long-bone run.
`fixtures/`: inputs of the extra regression.
