# SilicoGraft

**Bone graft healing, simulated in silico.**

SilicoGraft is a computer model of bone healing. Cells live on a 0.1 mm lattice (stem cells, fibroblasts,
chondrocytes, osteoblasts). They move, divide, change type and die. A finite-element analysis
([CalculiX](http://www.calculix.de/)) gives them the mechanical load. The model shows how a defect fills with bone and
how a graft resorbs. There are two models in one C++ source tree:

- **Long bone:** a sheep tibia with an empty 30 mm defect under a plate.
- **Dental:** a tooth socket after extraction, left empty or filled with β-TCP granules.

This is research code. It is not a medical device and must not be used to plan a treatment.

## What has been tested against experiments

| Model | Test | Model result | Data | Source in this repository |
|---|---|---|---|---|
| Long bone | Empty 30 mm defect of Perier-Metz 2022, 3 seeds | bone at day 90: 106 ± 1 mm³; at day 359: 479 ± 51 mm³, with a bridge along the plate over 98 % of the defect and no union | month 3: about 170 mm³ (experiment), about 150 mm³ (their simulation); the same bridge and no union at 12 months | `long_bone/docs/makale_karsilastirma.md` (in Turkish) |

The long-bone model gives less bone at month 3 than the experiment. The web site shows a newer set of runs, with bone
turnover switched on: 99 ± 2 mm³ at day 90 and 418 ± 6 mm³ at day 359 (3 seeds). Turnover did not bring the model closer to
the sheep.

The dental model was fitted by hand to one dog study, Hong 2014 ([dental/hong/README.md](dental/hong/README.md)). That is
a fit, not a validation: the same data were used to set the values. A calibration of the dental model on many published
experiments exists and will be published separately.

## Limits

- No dental result in this repository was tested on data the model had not seen.
- The dental model has rules for the empty socket and for β-TCP. It has no rules for other graft materials.
- The code has optional parts for oxygen, vessels, osteoclasts, macrophages and repair factors (signal stages A to E).
  They are experimental and switched off by default. Their tests against experiments are not published yet:
  [core/SIGNALS.md](core/SIGNALS.md).
- Some literature notes (`dental/literature/`) were made with the help of AI tools. Check the paper before you reuse a
  number.

## Short test (a few minutes, no CalculiX)

You need a git clone, g++ with C++17 and Python 3.10 or later. No Python package is needed.

```bash
core/tests/run_tests.sh               # signal solver, signal stages, parameter table, presets
core/regression/selftest_compare.sh   # the comparison helpers of the regression
```

A run of the model itself needs a mesh (`gmsh`, `meshio`) and, if the load matters, CalculiX `ccx` 2.17 or later.
How to run it: [core/README.md](core/README.md) (both models) and [dental/README.md](dental/README.md). The check
against stored outputs is `core/regression/run_golden.sh` ([how it works](core/regression/README.md)).

## Map

| Path | What it holds |
|---|---|
| `core/` | the model: `core/src` (C++), parameters, presets, unit tests, regression |
| [core/PARAMETERS.md](core/PARAMETERS.md) | every parameter with its default, range and meaning |
| [core/SIGNALS.md](core/SIGNALS.md) | the optional signal stages A to E: what each one computes |
| `dental/` | socket model: geometry, run tools, design, literature, the fit to Hong 2014 (`dental/hong/`) |
| `long_bone/` | sheep tibia model: geometry, run tools, results, 3D viewers |
| `site/`, `design/` | the project [web site](https://melihmarangoz.github.io/silicograft/) with its data ([format](docs/SITE_DATA_FORMAT.md)), and its build scripts |
| `film/` | an explainer film |
| [STATUS.md](STATUS.md) | where the project stands |
| [docs/GLOSSARY.md](docs/GLOSSARY.md) | Turkish file and folder names that stay for compatibility |

Short commit ids in the reports (for example `c9ee085`) belong to the development history, which is not published.

## Built on mechanobio_bone_2

This repository is built on **[camille-PM/mechanobio_bone_2](https://github.com/camille-PM/mechanobio_bone_2)** by
Camille Perier-Metz. Its commit history is kept here. That code implements the model published in:

> Perier-Metz C, Cipitria A, Hutmacher DW, Duda GN, Checa S. An in silico model predicts the impact of scaffold design in large bone defect regeneration. *Acta Biomaterialia* 145 (2022) 329–341.

Please cite that paper when you use the model.

## Licence

- SilicoGraft as a whole, and all its additions and modifications, is licensed under the **GNU Affero General Public License v3.0** (AGPL-3.0), copyright 2026 Melih Marangoz: see [LICENSE](LICENSE).
- Files from [camille-PM/mechanobio_bone_2](https://github.com/camille-PM/mechanobio_bone_2) (the upstream sources, now in `core/src`) remain under the **Apache License 2.0**, copyright their authors: see [LICENSE-APACHE-2.0](LICENSE-APACHE-2.0). Most of them were modified; [NOTICE](NOTICE) lists the files and the changes.
- The Apache-2.0 code is combined with the AGPL-3.0 code as the licences permit (Apache-2.0 is compatible with the GPLv3 family).
