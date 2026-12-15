# Signal stages A to E: design

Five optional parts of the model add signals and cell types to the core (`core/src`): stages A, B, C, D and E.

**State.** All of them are off by default, and they are experimental. This file describes what each stage computes. The
unit tests of their arithmetic are in `core/tests`. Their evaluation against published experiments is not published yet,
so nothing here says that a stage makes the model better. The default values are starting values from the literature or
assumptions. They are not fitted.

With every switch off, the stages draw no random numbers and change no lattice point. Both models then give the same
files as without this code.

Parameters, with defaults, ranges and units: [`PARAMETERS.md`](PARAMETERS.md), groups `sig` (A), `ocl` (B), `mac` (C)
and `gf` (D and E).

## The common grid and solver

The fields live on a coarse box grid over the healing region (edge `sig_h`: 0.2 mm in the dental model, 0.4 mm in the
long bone). Each day the lattice is counted into this grid: cell types, free points, bone, granules, perfused tissue and
vessels. Every field is then solved in its steady state:

`div(D grad c) - k c + s = 0`

D is the diffusion coefficient, k the decay and s the sources of the cells in the coarse cell. The solver is a
finite-volume scheme with conjugate gradients (`Signal_solver.cpp`). Units of the signals are relative: a level of 1 is
the level of a tissue made only of the reference cell.

## Stage A: oxygen, VEGF and vessels (`Signals.cpp`)

Switches: `sig_o2`, then `sig_vegf`, then `ang_mode`. Each one needs the one before it.

- **Oxygen.** `div(D grad p) - k p + k p_v - Q(p) = 0`. Perfused tissue and vessels exchange oxygen at the rate
  `k = o2_kv x (perfused + vascular share)` and the tension `p_v = o2_pv`. Cells use
  `Q(p) = Q_max p / (p + o2_km)`, with one `Q_max` per cell type (`o2_q_*`). The clot also uses oxygen, and this use fades
  as `exp(-clot_decay t)`.
- **VEGF.** Cells secrete VEGF at `vegf_r_*`, times `1 + (vegf_fold - 1) H(p)` with `H(p) = K^3 / (K^3 + p^3)` and
  `K = vegf_hif`. A cell without oxygen secretes `vegf_fold` times as much.
- **Vessels.** From day `ang_lag` a front grows from the perfused tissue into the healing region with the speed
  `v = ang_vmax V / (V + ang_ec50)`, V being the local VEGF. Granules, plate and implant block it. Cartilage blocks it
  until it is hypertrophic.

Couplings to the cell rules, each with its own switch:

| Key | Effect |
|---|---|
| `o2_osteo_gate` | low oxygen slows osteoblast differentiation and proliferation: factor `p^2 / (p^2 + o2_ob_k^2)`, 1 at `o2_pv` |
| `o2_chondro` | under the bone stimulus, stem cells below `o2_ch_p` become chondrocytes |
| `o2_death` | cells below `o2_death_p` die with the daily chance `o2_death_rate` |
| `ang_gate`, `ang_guides`, `ang_msc` | differentiation only on vascularised points; vessels guide it; vessels bring stem cells |

Outputs: `signals.csv`, `signals_depth.csv`, `sig_o2_<it>.bin`, `sig_vegf_<it>.bin`.

## Stage B: osteoclasts, RANKL and OPG (`Osteoclasts.cpp`)

Switches: `sig_rankl`, `sig_opg`, `oc_mode`. Stage B runs with or without stage A.

- **Fields.** RANKL comes from stem cells, other cells, the clot and the bundle bone of the socket wall. It stays near
  its source. OPG comes mainly from osteoblasts and is almost uniform.
- **Activation.** OPG binds RANKL: `R_a = RANKL / (1 + OPG / opg_K)`. The activation is
  `pi = R_a / (R_a + rankl_K)`.
- **Precursors** (`X_p`) enter from perfused tissue and vessels, move and die. On a mineral surface they fuse into
  osteoclasts at the rate `oc_k_form x pi x S_w`, S_w being the surface share of the coarse cell.
- **Osteoclasts** (`O`): `dO/dt = oc_k_form pi S_w X_p / oc_nuclei - O / oc_life`.
- **Resorption.** Each osteoclast removes `oc_res` um^3 of bone a day, and `oc_tcp_rel` times that of beta-TCP. The volume
  is taken as whole lattice points from the surfaces of the coarse cell. Targets: new bone (`oc_bone`), the socket wall or
  the bone ends (`oc_native`), granules (`oc_tcp`).
- **Granules** also dissolve at the first-order rate `tcp_dis_k`, which takes the place of `tcp_k`.
- **Species multipliers** `sp_tcp_dis`, `sp_oc_supply` and `sp_oc_res` scale the dissolution, the precursor supply and the
  resorption per cell. The dog is the reference (1).

Outputs: `osteoclasts.csv`, and `walls.csv` (height and width of the socket wall) in the dental model.

## Stage C: macrophages and inflammation (`Macrophages.cpp`)

Switch: `mac_mode`.

- **Debris** (`Db`), the clot. It starts as the free share of a coarse cell, never exceeds it, and macrophages clear it:
  `dDb/dt = -mac_phago (M1 + M2) Db`.
- **Monocytes** enter through the wall of the healing region and from vessels. Inflammation raises the supply by
  `R = mono_base + (1 - mono_base) I / (I + mono_K)`, I being the mean IL-1 + TNF.
- **M1 and M2.** A new macrophage is M1 with the share `I_p / (I_p + mac_pol_K)`, I_p being the local IL-1 + TNF. M1 switch
  to M2 at the rate `mac_k12 (1 + mac_eff Db) / (1 + I_p / mac_pol_K)`. They die at `mac_d1` and `mac_d2`.
- **Cytokines.** TNF-alpha, IL-1beta and IL-6 are three fields. M1 make them only while debris or a granule surface
  (S) stimulates them: factor `S / (S + mac_stim_K)`.
- **Neutrophils** (`neu_mode`): a pool that starts as the clot, stays within it and decays at `neu_k`. With it, the pool
  stands for the debris as a cytokine source and as the M1 stimulus.
- **Giant cells** (`mgc_mode`): macrophages on granule surfaces fuse at `mgc_k`. With `mgc_tcp` they resorb granules.

Couplings, each with its own switch: `mc_activity` (the cell rates follow `A = min(1, M / (M + K) (1 + K / mac_ref))`, with
M = M1 + M2 and K = `mc_act_K`, in place of the fixed activity window), `mc_msc` (low TNF helps and high TNF blocks bone
differentiation: `(1 + a T / (T + K_s)) / (1 + (T / K_i)^2)`), `mc_o2`, `mc_vegf`, `mc_rankl` and `mc_oc` (macrophages and
debris act on the fields of stages A and B). `sp_mac` and `sp_mgc` are species multipliers.

Output: `macrophages.csv`.

## Stage D: one repair factor (`RepairFactor.cpp`)

Switch: `gf_mode`; `gf_activity` lets the cell rates read it.

In the core, the cell rates are high for `activity_days` days and then drop to `late_factor`. Stage D replaces this fixed
window by one pool R that stands for PDGF, TGF-beta and BMP-2 together:

- the clot fills it at day 0: `R(0) = gf_clot x free share + gf_dose`;
- it decays, and cells refill it: `dR/dt = -gf_k R + S`, `S = gf_r_msc (MSC share + gf_r_ob x osteoblast share)`, plus a
  share of M2 macrophages with stage C on;
- the rates read `A(R) = min(1, (1 + K^n) R^n / (R^n + K^n))`, with `K = gf_K` and `n = gf_n`.

Output: `repair.csv`.

## Stage E: a clot term and a late term (`RepairFactor.cpp`, `gf_form`)

Stage E splits the activity in two parts:

`A = 1 - (1 - h)(1 - a_L)`

- **The late term a_L** is the response A(R) of stage D, with a pool that starts without the clot.
- **The clot term h** is `gf_clot` (at most 1) until the clot is used up. After that it decays as `exp(-gf_kf t)`.
  - *Form C* (`gf_form 3`): the clot term ends when the free share of the healing region first falls to `gf_Kc`. The day is
    interpolated between two iterations, and the trigger fires only once.
  - *Form L* (`gf_form 2`): it ends at the fixed iteration `gf_lag`. This form is for checks only.

`gf_Kc`, `gf_lag` and `gf_r_msc` are placeholders. `gf_form 0` is stage D unchanged.
