# SilicoGraft site data format: "sg-site", version 3

This file describes the data a web page needs to show SilicoGraft results: the sheep tibia gap and two human
tooth sockets. It is written so that a web developer who has never seen the project can write a viewer from it.
Everything a page shows comes from files in this format. No number is typed into HTML.

Written 2026-12-15. Tools: `site/tools/pack_site_data.py` (raw run folders to this format),
`site/tools/check_site_data.py` (checks a folder), `site/tools/convert_old_site_data.py` (today's site data to this
format), `site/tools/anon_check.py` (anonymity check of the socket package).

## 1. What a dataset is

There are two datasets, each in its own folder:

| folder | content | budget |
|---|---|---|
| `tibia/` | the sheep tibia gap healing over 360 days (one 3D lattice of 0.1 mm sites) | 22 MB |
| `sockets/` | two human tooth sockets (one empty, one with graft), healing over 182 days, plus the jaw meshes | 14 MB |

The first view of a viewer must need 3 MB of gzip data or less. `first_view` in the manifest lists those files.

```
<dataset>/
  manifest.json          what is in the folder, how to read it
  series.json            curves: one value per day, mean and SD over seeds, bands, literature boxes
  numbers.json           every number a page may quote, with run ids and the check it answers
  SHA256SUMS             sha256sum format, one line per file except itself
  grid/<id>.u8.gz        voxel frames of the whole object, every 10 days (tibia) or weekly (sockets)
  grid/<id>_bone.u8.gz   tibia only, optional: bone share of every voxel (section 5)
  slab/<run>_j<J>_k<K>.u8.gz   tibia only: cell-level tiles, 0.1 mm, daily, of the frontal slab
  static/*.glb, static/mandible_strain.bin.gz   sockets only: jaw, teeth, bridge, implants, crowns, surface strain
```

All files ending in `.gz` are plain gzip (RFC 1952) with no file name and no time stamp. In a browser:
`new Response(blob.stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer()`.
All numbers in binary files are single bytes. There is no byte-order question in `grid` and `slab`.
JSON files are UTF-8.

## 2. Axes, units, planes

- Lengths are in mm, times in real days. Percent means percent of the region's lattice points.
- A voxel or site index is (x index, y index, z index). In every array the x index runs fastest.
- **Plane x = 0 is the frontal plane. Plane y = 0 is the sagittal plane.**
- Tibia frame (also called the lattice frame): site (i, j, k) of the 0.1 mm lattice sits at
  x = i * 0.1 - 18, y = j * 0.1 - 18, z = k * 0.1 (mm). The plate is on the +y side. The distal bone end is at z = 0.
  The lattice has 361 x 361 x 401 sites. The frontal plane x = 0 is i = 180. The sagittal plane y = 0 is j = 180.
- Socket frame (the jaw frame): x = patient left, y = superior, z = anterior. The origin is the centroid of the
  mandible surface. The meshes in `static/` use the same frame. A grid's `origin_mm` is the minimum corner of its
  box in this frame. A voxel (i, j, k) covers `origin_mm + voxel_mm * [i, i+1) x [j, j+1) x [k, k+1)`.
- For a tibia grid, `origin_mm` is the position of site (0, 0, 0). Voxel (a, b, c) holds the sites 4a..4a+3 (and so on),
  so its centre is at `origin_mm + 0.4 * (a, b, c) + 0.15`.

## 3. Codes

One table for every viewer, in `manifest.codes`. A byte in `grid` or `slab` is one of these:

| code | meaning | lattice code(s) of the model |
|---|---|---|
| 0 | empty (clot, granulation tissue, marrow space that is not yet marrow) | 0 |
| 1 | stem cell | 1 (6 while migrating) |
| 2 | woven bone (osteoblast, new bone) | 2 (7 while migrating) |
| 3 | lamellar bone (mature bone made by turnover) | 15 |
| 4 | cartilage (chondrocyte) | 4 (9 while migrating) |
| 5 | fibrous tissue (fibroblast) | 5 (10 while migrating) |
| 6 | marrow (made by turnover) | 16 |
| 7 | graft granule (beta-TCP) | 12 |
| 8 | native bone (cortex of the tibia ends, socket wall; fixed, no cells) | 11 |
| 9 | metal (fixation plate, implant) | 13 |
| 255 | outside: not part of the model domain, nothing to draw | 14 (soft-tissue cover) and everything outside |

Codes 3 and 6 exist only when the run uses bone turnover (rule sets that have it). They never occur in the sample
made from today's site data (`rules: "upstream"` and `"hand-set x3.5"`). Any other byte is an error and the checker fails.

## 4. manifest.json

Fields (all present unless marked optional):

| field | meaning |
|---|---|
| `format`, `version` | `"sg-site"` and `3` |
| `dataset` | `"tibia"` or `"sockets"` |
| `title` | text for the page. Optional: `title_tr`, and `notes` with `notes_tr` (what a reader must know about the data) |
| `model` | the model state that made the data: `code_commit` (git hash), `rule_set` (name), `rules` (short text a page may print, e.g. `"upstream"`, `"hand-set x3.5"`, `"v0009"`), `registry_version`, `preset_sha256`, `calculix_version`, `threads`, `time_scale` (real days per iteration: 1 for the tibia, 2.0806 for the human sockets with v0009, 3.5 for the old hand-set sockets). Unknown values are `null`. |
| `frame` | `axes` (text), `frontal_plane`, `sagittal_plane` |
| `codes` | the table of section 3 |
| `days` | real day of every frame of every grid, strictly increasing. `days[f]` is the day shown by frame `f`. |
| `voxel_rule` | how a voxel is made from lattice sites (text and numbers, section 6) |
| `grids[]` | one entry per grid file: `id`, `run`, `socket` (sockets only, else `null`), `file`, `dims` [nx, ny, nz], `voxel_mm`, `origin_mm` [x, y, z], `frames`, `raw_bytes`. Tibia, optional: `bone_share` (path of the bone-share file) and `bone_sites` (bone sites of the whole lattice per frame, counted from the lattice) |
| `slabs[]` | tibia only, section 7 |
| `runs[]` | one entry per run, below |
| `static` | sockets only: `meshes` (name to path of a `.glb`), `surface_strain` (description of `mandible_strain.bin.gz`) |
| `files[]` | every file except `manifest.json` and `SHA256SUMS`: `path`, `bytes`, `sha256`, `kind` (`grid`, `share`, `slab`, `series`, `numbers`, `mesh`, `strain`) |
| `first_view` | paths a viewer needs for its first picture. With `manifest.json` they gzip to 3 MB or less. |
| `budget_bytes` | size limit of the dataset (sum of `files[].bytes` plus the manifest) |

A run (`runs[]`):

| field | meaning |
|---|---|
| `id` | unique run id. Tibia example: `T2_bagsiz_orijinal_t12345` (arm, plate, sign, seed) |
| `label` | text for a legend |
| `label_tr` | optional: the same text in Turkish. Every `<key>_tr` field needs its English `<key>` beside it (checked) |
| `arm` | rule arm (`T0` previous rules, `T1`, `T2`, `upstream`, `v0009`, `v0008`, ...) |
| `role` | `main`, `control`, `comparison`, `variant` or `sample` |
| `seeds` | seeds of the repeats whose mean and SD are in `series.json` |
| `frame_seed` | the seed whose cells are in the grid and slab files |
| `params_full_sha256` | seed to sha256 of that run's `params_full.txt` (`null` when not known) |
| `time_scale` | real days per iteration of this run |
| `same_cells_as` | `null`, or the id of a run whose cells this run shows too (a loaded run whose healing equals the unloaded one). Such a run has no grid of its own: its `grids` points to the same entries. A run packed by `pack_site_data.py` has no curves of its own either (`series` is `false`): the packer compared every lattice with the same seed of the named run, byte by byte, so a page shows that run's curves. |
| `grids` | map from `"main"` (tibia) or the socket id to a grid `id` |
| `slab` | slab id or `null` |
| `series` | `true` when `series.json` has this run |
| `arms` | sockets: socket id to text (`"empty"`, `"beta-TCP"`, ...) |
| `loading`, `clinical`, `implants` | sockets, optional, as in the old site. Two runs with the same load have the same `loading` text |
| `rules`, `plate`, `sign`, `prosthesis`, `note` | optional texts: rules of this run when they differ from `model.rules`, `"unbonded"` or `"bonded"`, `"original"` or `"Claes-Heigele"`, the prosthesis, a remark. `loading_tr`, `rules_tr` and `note_tr` are their Turkish texts |

Short example (tibia, one run):

```json
{
 "format": "sg-site", "version": 3, "dataset": "tibia", "title": "Sheep tibia gap",
 "model": {"code_commit": "452af87", "rule_set": "v0009 turnover + osteoclasts (T2)", "rules": "v0009 rules, dog-socket values",
           "registry_version": "v0009", "preset_sha256": "ab12...", "calculix_version": "2.21", "threads": 1, "time_scale": 1.0},
 "frame": {"axes": "lattice frame: x = i*0.1-18, y = j*0.1-18 (plate at +y), z = k*0.1, mm",
           "frontal_plane": "x = 0", "sagittal_plane": "y = 0"},
 "codes": {"0": "empty", "1": "stem cell", "2": "woven bone", "3": "lamellar bone", "4": "cartilage", "5": "fibrous tissue",
           "6": "marrow", "7": "graft granule", "8": "native bone", "9": "metal (plate, implant)", "255": "outside"},
 "days": [0, 10, 20, 30, "...", 350, 359],
 "grids": [{"id": "T2_bagsiz_orijinal_t12345", "run": "T2_bagsiz_orijinal_t12345", "socket": null,
            "file": "grid/T2_bagsiz_orijinal_t12345.u8.gz", "dims": [91, 91, 101], "voxel_mm": 0.4,
            "origin_mm": [-18.0, -18.0, 0.0], "frames": 37, "raw_bytes": 30946097}],
 "slabs": [{"id": "T2_bagsiz_orijinal_t12345", "run": "T2_bagsiz_orijinal_t12345", "i_range": [175, 185], "site_mm": 0.1,
            "origin_mm": [-0.5, -18.0, 0.0], "dims": [11, 361, 401], "tile_sites": [100, 100], "frames": 360,
            "days": [0, 1, 2, "...", 359],
            "tiles": [{"file": "slab/T2_bagsiz_orijinal_t12345_j0_k0.u8.gz", "j0": 0, "k0": 0, "nj": 100, "nk": 100}]}],
 "runs": [{"id": "T2_bagsiz_orijinal_t12345", "label": "Turnover + osteoclasts", "arm": "T2", "role": "main",
           "seeds": [12345, 2, 3], "frame_seed": 12345, "params_full_sha256": {"12345": "9f...", "2": "3c...", "3": "e1..."},
           "time_scale": 1.0, "same_cells_as": null, "grids": {"main": "T2_bagsiz_orijinal_t12345"},
           "slab": "T2_bagsiz_orijinal_t12345", "series": true}],
 "files": [{"path": "grid/T2_bagsiz_orijinal_t12345.u8.gz", "bytes": 912345, "sha256": "...", "kind": "grid"}],
 "first_view": ["series.json", "numbers.json", "grid/T2_bagsiz_orijinal_t12345.u8.gz"],
 "budget_bytes": 22000000
}
```

## 5. grid files

`grid/<id>.u8.gz` is gzip of one `uint8` array of shape `[frames][nz][ny][nx]` (C order, x fastest).
The size after gunzip is exactly `frames * nx * ny * nz` = `raw_bytes`. Frame `f` shows day `days[f]`.
Voxel (i, j, k) of frame f is at byte `((f * nz + k) * ny + j) * nx + i`.

- Tibia: one grid per run, `dims` [91, 91, 101], voxel 0.4 mm, 37 frames (days 0, 10, ..., 350 and 359).
  A viewer draws a voxel unless its code is 0 or 255. The grid also holds the fixed anatomy: native bone (8) of
  the bone ends and the plate (9), so a viewer can draw the whole specimen from this one file.
- Tibia bone share (optional, `grids[].bone_share`, `kind: "share"`): `grid/<id>_bone.u8.gz`, gzip of a `uint8` array with
  the same shape, frames and byte order as the grid. Byte = percent of the voxel's 64 lattice sites that are bone (code 2 or 3 before
  the voxel rule), `floor(100 * bone sites / 64 + 0.5)`, 0 to 100. It exists because a voxel coded as bone is drawn
  for as little as 8 of 64 sites. A page that draws a bone voxel as solid shows too much bone. A page can scale the voxel
  (cube edge = 0.4 mm x (share / 100)^(1/3)) or its opacity by the share. The grid's code and colour stay as they are.
  Volumes are NEVER computed from voxels or shares: read them from `series.json`. The shares add up to the lattice's bone volume
  within rounding: `sum(share of a frame) x 0.00064 mm3` (a full voxel is 64 sites x 0.001 mm3 = 0.064 mm3) equals
  `bone_sites[frame] x 0.001 mm3` to within 0.5 share point per voxel. A bone voxel (grid code 2 or 3) has a share of 3 or more: the 8 of 64 sites
  of the voxel rule may be another tissue, and bone then wins by its weight with as few as 2 sites (about 1 in 100 bone voxels holds fewer than 8). Viewers that do not know the file ignore it. Not made for sockets. The packer writes it
  for the main run by default (spec `bone_share`: `"main"`, `"all"` or `false`) to keep the size budget.
- Sockets: one grid per socket and unique healing run (`<run>_s<socket id>`), voxel 0.2 mm, 27 weekly frames
  (days 0, 7, ..., 182). A run with `same_cells_as` has no grid of its own.
  Only the socket interior is coded. Everything else (wall, implant surface outside the socket, soft tissue) is 255,
  except implant voxels inside the socket box, which are 9.

How a frame index maps to a day: read `days[f]`. Frame f is the lattice file `lattice_<days[f]>.raw` for the
tibia (the day label is the iteration number). For sockets, frame 0 is the initial state (`lattice_999.raw`), and
a later frame is iteration `round(day / time_scale) - 1`, whose real day is `(iteration + 1) * time_scale`. `days`
holds that real day, so with a time scale of 2.0806 the weekly frames sit at days 6.2418, 14.5642, ... A page prints
`days[f]` rounded.

## 6. How a voxel is made (the `voxel_rule` field says the same in words)

Tibia, 4 x 4 x 4 lattice sites (0.4 mm), after the mapping of section 3, sites outside the lattice count as 255:
1. If a tissue code (1 to 7) has at least 8 of the 64 sites, the voxel shows the tissue with the largest
   weight x count (weights: stem cell 1, woven 4, lamellar 4, cartilage 2, fibrous 2, marrow 1, granule 4; ties go to the lowest code).
2. Else 9 if at least 8 sites are metal, else 8 if at least 8 sites are native bone, else 255 if at least 32 sites
   are outside, else 0.

Sockets, 2 x 2 x 2 lattice sites (0.2 mm). A site is a socket site when the day-0 lattice holds neither native bone,
nor implant, nor soft-tissue cover there.
1. The voxel is inside when at least 4 of its 8 sites are socket sites. If not, it is 9 when at least 4 sites are implant, else 255.
2. An inside voxel is drawn when at least 40 % of its socket sites hold a cell or graft (codes 1 to 5 and 7). Its code is the most
   frequent such code. Ties: woven bone, lamellar bone, graft, stem cell, fibrous, cartilage.
3. An inside voxel that is not drawn is 6 if at least half of its socket sites are marrow, else 0.

For the tibia the voxels show MORE bone than the lattice holds: weight 4 and a threshold of 8 of 64 sites let a voxel count as bone
when it holds few bone sites. Measured on the sample slab of the main run (sites in bone voxels that are bone sites): 55 % at day 70,
54 % at day 100, 38 % at day 180, 30 % at day 250, 38 % at day 359. Do not read volumes from voxels. Volumes always come from
`series.json`; the optional bone share (section 5) corrects the drawing. Marrow made by turnover is scattered between lamellar sites (at most 22 of 64 sites
in a voxel of the 2026-12 main run), so code 6 never appears in that 0.4 mm grid although `series.json` and the 0.1 mm slab hold it: do not use the grid
to decide whether a run has marrow. For the sockets the voxels show about 4 to 8 points more
new bone than the 0.1 mm lattice; `series.json` has the exact values.

## 7. slab files (tibia only)

The cell-level view needs single 0.1 mm sites. The slab is the frontal slab of the lattice: sites with
i from `i_range[0]` to `i_range[1]` (175 to 185, 11 sites, 1.1 mm, centred on the plane x = 0), all j and k,
every day (360 frames). It is cut into tiles of `tile_sites` [100, 100] sites in j and k (the last tile in a direction
is smaller). A tile file is gzip of `uint8 [ni][nj][nk][frames]`: **one site's whole history is contiguous**
(frame fastest). Site (i, j, k) of the slab, day index f, is at byte `(((i - i0) * nj + (j - j0)) * nk + (k - k0)) * frames + f`
with `nj`, `nk` the tile's own sizes. A tile that is 255 everywhere is not stored: a viewer treats a missing tile as 255.
The size after gunzip is `ni * nj * nk * frames`.
`slabs[].days` lists the day of each frame (0 to 359, one per iteration). `origin_mm` is the position of slab site (0, 0, 0)
(that is lattice site (i0, 0, 0)).

## 8. series.json

```json
{"format": "sg-site-series", "version": 3, "dataset": "sockets",
 "runs": {"baseline": {
    "label": "...", "time_scale": 2.0806,
    "days": [0.0, 2.0806, 4.1612, "..."],
    "seeds": [1, 2, 3],
    "regions": {"32.whole": {"unit": "percent", "q": {
        "new_bone": {"mean": [0.0, "..."], "sd": [0.0, "..."], "n": 3},
        "bone_implant_contact": {"mean": ["..."], "sd": null, "n": 3}}}},
    "bands": {"32.whole": {"quantity": "new_bone", "kind": "5-95 % over parameter draws", "n": 30, "lo": ["..."], "hi": ["..."]}},
    "curves": [{"id": "x2.5.32", "label": "...", "region": "32.whole", "quantity": "new_bone", "days": ["..."], "values": ["..."]}]}},
 "expected": {"32.core": [{"quantity": "new_bone", "day": 90, "value": 35, "low": 25, "high": 45}]},
 "definitions": {"whole": "..."}}
```

- `runs.<id>.days` is the x axis of that run: one point per iteration, day 0 first (real days). It is NOT the frame
  axis of the grids. Frame days are `manifest.days`.
- `regions`: tibia `callus` (unit `mm3`, quantities `stem`, `woven`, `lamellar`, `cartilage`, `fibrous`, `marrow`, `bone` = woven + lamellar)
  and `plate_side` (unit `percent`, quantity `bridge`, with its own `days`: percent of defect slices with bone along the plate).
  Sockets: `<socket id>.whole` (the whole socket) and `<socket id>.core` (a virtual core 2.3 mm wide and 6 mm long along the
  socket axis from the crest, like a biopsy; missing when an implant fills it). Unit `percent` of the region's points, with
  quantities `empty`, `stem`, `woven`, `lamellar`, `cartilage`, `fibrous`, `marrow`, `granule` and the sums the old site used:
  `new_bone` = woven + lamellar, `residual_graft` = granule, `stem_cells`, `soft_tissue` = fibrous, `clot_or_marrow` = empty + marrow.
  `bone_implant_contact`: percent of the socket sites touching the implant that hold bone.
- A quantity has `mean`, `sd` (SD over seeds, `null` when n < 2) and `n` (seeds). Arrays have one value per `days` entry.
- `bands`: 5 to 95 percent of `quantity` over parameter draws, for each region. Draws have their own time scale, so they are compared at
  real days. The band is parameter spread only: not the model error, not the error of the emulators behind the fit. `curves`: other named curves with their own `days`
  (another release, another time scale).
- `expected`: literature boxes (value with low and high at a day) per region. Optional `arm` says which socket content the box is for
  (`"empty"` or `"beta-TCP"`): a page draws a box only beside a run whose `arms` has that text for the socket.

## 9. numbers.json

```json
{"format": "sg-site-numbers", "version": 3, "dataset": "tibia",
 "numbers": [{"id": "E1.T2.bone_day90", "check": "E1", "unit": "mm3", "what": "Callus bone ...", "runs": ["T2_..."],
              "value": 71.3, "sd": 2.0, "n": 3}]}
```

A page finds an entry by `id` and prints `value` (and `sd`, `n`). `value` is `null` until the run exists. Checks: E1 to E3 (tibia),
S1 to S8 (sockets), fixed before the runs. An optional `note` may explain a value. Optional `label` and `label_tr`
are short names a page can print. An entry of S1 to S5 or S7, S8 is a test of the method, not a healing result: a page shows it only with its label.
A page prints no number that is not in this file.

## 10. Static files (sockets)

`static/<name>.glb`: binary glTF meshes in the jaw frame: mandible, teeth, bridge, bridge_ovate, implants, crowns.
`static/mandible_strain.bin.gz`: gzip of `float16` (little endian) `[cases][vertices]`, microstrain, case-major; one row per
load case in `manifest.static.surface_strain.cases`, one column per vertex of `mandible.glb` in its order.
These files are byte for byte the ones the public site ships. They are not changed by a rerun.

## 11. Rules a package must keep

- Every file is in `files[]` with the right `bytes` and `sha256`. No unlisted file.
- Every byte of every grid and tile is a code of section 3.
- Sizes: dataset at most its budget, first view at most 3 MB gzip. `check_site_data.py` tests all of this and exits 1 on any problem.
- Anonymity (sockets): no name, date, DICOM field, path with a user name, and no mesh or volume that the public site
  does not already ship. `anon_check.py` tests this. The folder `static/` may hold only files whose sha256 is in `site/tools/public_assets.sha256`.
- Compatibility: a viewer must refuse `format` other than `sg-site` or `version` above 3. New optional fields may appear; a viewer
  ignores fields it does not know.

## 12. From run folders to a package

The packer that reads the raw runs (`pack_site_data.py`) and its checker are not part of this repository yet. Tibia curves come
from the model's own daily table, socket curves from counts of the stored lattices. Other mentions of these scripts above refer to
the same tools.
