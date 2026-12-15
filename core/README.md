# SilicoGraft shared core (`core/`)

One C++ source tree for both agent-based bone-healing models of SilicoGraft:

- **long bone** (`model long_bone`): the CalculiX port of mechanobio_bone_2 (Perier-Metz 2022), a sheep tibia
  with a 30 mm segmental defect under a fixation plate. Until 2026-11-25 in `long_bone/src`.
- **dental** (`model dental`): the extraction-socket model with beta-TCP granules, the L2a tissue states and the
  L2b vascular options (`dental/README.md`). Until 2026-11-25 in `dental/src`.

With its default parameters the core reproduces each old copy bit for bit: `regression/REPORT.md` (2026-11-25)
and the regression of the merged tree on 2026-11-29 ("Regression" below), which also
covered masks, implants, `bc_file`, the L2b options, the bonded plate and the Claes sign. After that run the old
copies were removed; they are in the history of this repository (commit `460bb35`), and `regression/README.md` says how
to compare old and new binaries. The day-to-day check is `regression/run_golden.sh` (stored outputs of three short
runs). The shared tree added no biology itself; the optional signal stages (`SIGNALS.md`) are built on it.

## Layout

| File | What it holds |
|---|---|
| `src/header.h` | geometry include (mesh header), constants, lattice codes, `struct Params` (all runtime parameters), every declaration |
| `src/main.cpp` | the daily loop of both models |
| `src/Params.cpp` | per-model defaults (`Set_model_defaults`), `params.txt` reader, `params_used.txt` |
| `src/Model.cpp` | dispatch of the model-specific steps on `P.model` |
| `src/Model_long_bone.cpp` | long bone: plate and bone ends, lattice at the callus mesh corner, marrow and periosteum seeding, marrow cavity for migration, `kesit_eleman.bin`, the 823 N / 9777 N.mm load step, `istatistik.csv` |
| `src/Model_dental.cpp` | dental: `lattice_init.raw`, implant, wall-lining seeding, zones, `lattice_element.bin`, far-field strain or `bc_file` steps, `statistics.csv`, `zones.csv`, `section_daily.bin` |
| `src/Cell_differentiation.cpp`, `Cell_proliferation.cpp`, `Cell_migration.cpp`, `Jump_migration.cpp`, `Cell_mitosis.cpp`, `Cell_age.cpp`, `Neighbour_presence.cpp` | cell rules, shared |
| `src/Rule_utils.cpp` | `sg_count` (how many cells act at a rate, by `P.counting`), `Neighbour_guides`, the graft activity factor |
| `src/Read_stimulus.cpp` | CalculiX `.dat` reader and the mechanoregulation (Claes-Heigele) classes, shared |
| `src/Update_model.cpp` | rule of mixtures and the CalculiX deck (template and load step per model) |
| `src/Granules.cpp` | beta-TCP granules (dental) |
| `src/Vessels.cpp` | L2b vascular front, cell supply, two-phase time scale (dental, off by default) |
| `src/Extensions.cpp` | extension points; they call the stage A signal module (`Sig_init`, `Sig_daily`, `Sig_end_of_day`), a no-op with its switches off |
| `src/Signals.cpp` | stage A signal module: oxygen and VEGF fields, vessels, couplings to the cell rules, `signals.csv` (`SIGNALS.md`; off by default) |
| `src/Signal_solver.h`, `src/Signal_solver.cpp` | general steady reaction-diffusion solver used by `Signals.cpp`, `Osteoclasts.cpp` and `Macrophages.cpp` |
| `src/Osteoclasts.cpp`, `src/Signals_internal.h` | stage B: RANKL and OPG fields, the osteoclast lineage, resorption of bone, socket wall and granules, `osteoclasts.csv`, `walls.csv` (`SIGNALS.md`; off by default); the coarse grid shared with stage A |
| `src/Macrophages.cpp` | stage C: debris, monocytes, M1 and M2 macrophages, TNF-alpha, IL-1beta, IL-6, giant cells on granules, the activity and TNF factors of the cell rules, `macrophages.csv` (`SIGNALS.md`; off by default) |
| `src/RepairFactor.cpp`, `src/RepairFactor_math.h` | stages D and E: one repair-factor pool in place of the activity window, the clot term and the late term, `repair.csv` (`SIGNALS.md`; off by default) |
| `src/CT_dump.cpp` | `ct_<day>.bin` lattice dumps for a comparison with CT images (written only with `ct_days`) |
| `src/Read_node_file.cpp`, `Read_element_file.cpp`, `Extremes_element.cpp`, `Lattice_point_in_element.cpp`, `Plane_intersection.cpp`, `Write_raw_lattice_file.cpp`, `nrand.cpp` | mesh reading, lattice mapping, raw dumps, random engine: identical in both old copies, now once |
| `build.sh` | build for one mesh |
| `regression/` | goldens (`run_golden.sh`, `golden/`), the old-vs-new regression scripts, `REPORT.md`; how to run each: `regression/README.md` |

Code marks: `[CCX]` CalculiX port, `[DENTAL]` socket model, `[L2A]`, `[L2B]`, `[LEARN]` parameters for sensitivity
analysis and calibration, `[SIG]` and `[STAGE B]` to `[STAGE E]` signal stages, `[CORE]` this merge.

## Design

1. **Geometry stays compile-time, rules are runtime.** The lattice and mesh sizes are array dimensions, as
   upstream, so a binary is built per mesh. The mesh folder says which model it is: `model_info.h` (dental mesh)
   or `model_bilgi.h` (long-bone mesh; the lattice is upstream's 361 x 361 x 401). `header.h` picks it with
   `__has_include`.
2. **One `struct Params` for both models.** Every rule is a runtime parameter. The model sets the defaults that
   differ (`Set_model_defaults`): with them the core reproduces each old copy exactly.
3. **`model` is a runtime setting** (`model long_bone` or `model dental` in `params.txt`). Its default comes from
   the mesh, and a value that contradicts the mesh stops the run. The model selects the geometry-bound steps:
   day-0 lattice and cell sources, the marrow cavity, the deck template and load, and the output files.
4. **Dental features that need the socket geometry** (`granule_fraction`, `cover_source`, `bc_file`, `bc_file2`,
   `vessel_mode`, `wall_supply`, `primary_output`, `time_scale`, `ts_ratio`) stop a long-bone run with an
   error. The general bone rules (rates, activity window, late factor, stimulus mode, lower window, remodelling,
   L2a turnover and mechanostat, matrix day, counting) run in both models. Porting them to the long bone is a
   later step and will change its results on purpose.
5. **Bit identity is part of the design.** Where the old copies computed the same rule differently, a parameter
   keeps both ways (`counting`, `diff_cap`), and each model's default is its old way. Nothing new draws random
   numbers unless it is switched on.

## Build

```bash
core/build.sh <mesh_dir> <binary> [g++ flags...]
```

`<mesh_dir>` is a folder made by `dental/geometry/socket_geometry.py` (or `socket_from_masks.py`) or by
`long_bone/geometri/uzun_kemik_geometri.py`. The old compile-time flags still work and set defaults:
`-DNUMBER_ITERATIONS_OVERRIDE=N` (array size and default run length), `-DRAW_WRITE_INTERVAL=N`,
`-DCLAES_HEIGELE_BASMA_POZITIF` (`claes_sign 1`), `-DFORCE_STIMULUS=2`, `-DSG_UPSTREAM_COUNTING`
(dental `counting 1`), `-DSG_COVER_GUIDES`, `-DFARFIELD_STRAIN=x`, `-DSEED_FRACTION`, `-DLINING_VOXELS`,
`-DSEED_PATTERN`, `-DSTIMULUS_FILE`, `-DFE_CMD`.

## Running each model

The run scripts build the core (`core/build.sh`) and copy what a run needs:

```bash
# dental (dental/README.md, "Running it")
dental/tools/prepare_run.sh ~/sg/meshes/m08 ~/sg/runs/baseline
cd ~/sg/runs/baseline && ./mechanobio 1 > log.txt 2>&1
# many dental sets: build once, then dental/tools/run_sets.py --build <build> ...

# long bone (unbonded plate, seed 12345, 360 days)
python3 long_bone/geometri/uzun_kemik_geometri.py --kallus-boyu 1.7 --cikti ~/kosular/ag_h1.7_bagsiz
long_bone/araclar/kosu_hazirla.sh ~/kosular/ag_h1.7_bagsiz ~/kosular/bagsiz_orijinal_t12345 orijinal
cd ~/kosular/bagsiz_orijinal_t12345 && OMP_NUM_THREADS=8 ./mechanobio 12345 > kosu_log.txt 2>&1
```

`SG_CORE=0` (the legacy copies) works only in a checkout that still has them (commit `460bb35`); elsewhere the scripts stop
with a message. Each build writes a record (`build_info.txt` / `derleme_bilgisi.txt`: tree, commit, compiler,
flags, CalculiX version). A run folder may hold `params.txt` (`name value` lines). The values used are written to
`params_used.txt`, in the format of the old copies: for the dental model the core keys (`fe_every` included) are
written only when they differ from the dental defaults, so the file is byte-identical with the legacy one.
`params_full.txt` lists every key with its exact value and is itself a valid `params.txt`. Pin
`OMP_NUM_THREADS` (long bone) or `SG_CCX_THREADS` (dental, default 1): CalculiX results change with the thread
count.

## Parameters

All runtime parameters, with their defaults per model, ranges and meanings, are in
[`PARAMETERS.md`](PARAMETERS.md). It is generated from [`src/params.def`](src/params.def), the one definition of
every key (`tools/gen_params_doc.py`; `--check` fails when the file is stale). Keys marked *dental only* there
need the socket geometry and are rejected with `model long_bone`.

"Default" means two different things. The **code default** (an empty `params.txt`, `presets/upstream.txt`)
reproduces the code each model came from; it is not a calibrated model. The **milestone-3b hand fit**
(`presets/hong_m3b_dog_empty.txt`, `presets/hong_m3b_dog_btcp.txt`) is the fit to the dog sockets of Hong 2014.

The detailed meaning of the dental parameters and the values of the Hong fit are in `dental/README.md` and
`dental/hong/README.md`.

## Outputs

Both models: `lattice_<it>.raw` (uint8 lattice), `lattice_999.raw` (day 0), `stimulus_<it>.bin`,
`differentiation.txt`, `proliferation.txt`, `migration_distribution.txt`, `params_used.txt`, `params_full.txt`, the last CalculiX
deck and `.dat`.

- **Long bone:** `istatistik.csv`, `kesit_eleman.bin`, `uz_yerdegistirme.txt` (written by `run.sh`). The file
  names stay Turkish because the long-bone tools (`long_bone/araclar`) read them.
- **Dental:** `statistics.csv`, `zones.csv`, `section_daily.bin`, `lattice_element.bin`, `mech_<it>.bin`,
  `mechanics.csv`, `granules.csv`.

## Extension points

They are in `src/Extensions.cpp`. Each hook calls the stage A signal module (`src/Signals.cpp`, `SIGNALS.md`):
`Extensions_init` calls `Sig_init`, `Daily_hook` calls `Sig_daily`, and `Daily_end_hook` (end of each day) calls
`Sig_end_of_day`. With the signal switches off (the default, `sig_o2 0`) every call returns at once: it draws no
random numbers and changes no lattice point, so both models stay bit-identical to the core before stage A.

- **Per-site state slot:** `g_site_state` holds `P.site_channels` floats per lattice point, channel-major. Index
  it with `site_index(c, i, j, k)`. The slot is allocated in `Extensions_init` only when `site_channels > 0`.
- **`Extensions_init(lattice, lpe)`:** called once when the day-0 lattice is complete (cells seeded, granules
  placed), before the initial FE solution.
- **`Daily_hook(lattice, age, lpe, stimulus, iter)`:** called every iteration after the stimulus of the day is
  known (`Read_stimulus`, `force_stimulus`) and before the cell rules (differentiation, proliferation,
  migration).

A further signal module would set `site_channels` to its number of fields and initialise them in `Extensions_init`. In
`Daily_hook` it would update them (sources from the cells, diffusion, decay) before the cell rules read them. It
should add its parameters to `src/params.def` with defaults that switch it off, so the goldens stay
bit-identical.

## Regression

`regression/run_regression.sh` builds old and new binaries for the same mesh and flags, runs them with the same
seed and thread count, and compares every output file with `cmp`. On 2026-11-25 (CalculiX 2.21) every
compared file was byte-identical: the dental cases (Hong milestone 3b, the L2a mechanostat, milestone-1 variants) and
the long bone (seed 12345, unbonded plate) over 20 days and over the full 360 days (413 files). Run the long bone with `OMP_NUM_THREADS=1` for such comparisons: at 8
threads CalculiX 2.21 does not repeat its own `.dat` bit for bit (`regression/ccx_repeat.sh`), and that
changes element stimuli near the class thresholds. Energy per run at several thread counts:
`regression/energy/table.md` (16 CalculiX threads was fastest and cheapest; most of a run is single-threaded C++).

On 2026-11-29 the merged tree (parameter table, `params_full.txt`, build records) was compared again,
CalculiX on 1 thread: `run_regression.sh` (the cases above, long bone 20 days) and
`run_regression_extra.sh` (masks, implants, `bc_file`, L2b options, bonded plate, Claes sign). All compared files were
identical, the only extra files being `params_full.txt` and the long-bone `params_used.txt`.
The old copies were removed after that run. Since then the check is
`regression/run_golden.sh`: three short runs against the md5 sums in `regression/golden/`. Old against new can still
be run (`regression/README.md`).
