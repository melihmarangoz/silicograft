# Status

Last updated: 2026-12-15.

## Model code

- One model tree, `core/src`, for the long-bone and the dental model ([core/README.md](core/README.md)). Its parameters are
  one table, `core/src/params.def` ([core/PARAMETERS.md](core/PARAMETERS.md)). Every run also writes `params_full.txt`.
- `dental/src` and `long_bone/src` were removed on 2026-11-29 after the merged tree matched them file for file. They are
  in the history (last in commit `460bb35`). How to run old against new: `core/regression/README.md`.
- Checks in CI (`.github/workflows/ci.yml`): unit tests (`core/tests/run_tests.sh`) and three short runs against stored
  outputs (`core/regression/run_golden.sh`).

## Long bone

- Compared with the empty defect of Perier-Metz 2022: the bridge and the missing union agree; bone at month 3 is too low.
  Numbers: `README.md` and `long_bone/docs/makale_karsilastirma.md` (in Turkish).

## Dental

- Fitted by hand to the dog sockets of Hong 2014, empty and with β-TCP: `dental/hong/README.md`. The values are the presets
  `core/presets/hong_m3b_*.txt`.
- A calibration on many published experiments exists and will be published separately.

## Signal stages A to E

- In the code, off by default, experimental: [core/SIGNALS.md](core/SIGNALS.md). Their tests against experiments are not
  published yet.

## Open

- The dental model has not been tested on independent data in this repository.
