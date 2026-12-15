"""Synthetic label volume for the mask-model case of core/regression/run_regression_extra.sh.

Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE).

No patient data: a block of jaw bone drawn from simple shapes, as input for dental/geometry/socket_from_masks.py.
Writes <out>/labels.nii.gz (NIfTI-1, uint8, isotropic 0.2 mm grid, array axes x, y, z) and <out>/sockets.json.
  label 0 soft tissue / air, 1 bone (x 0-16, y 1.5-10.5, z 0-10 mm; crest at z = 10), 2 tooth (a root, radius
  0.9 mm, axis x = 8, y = 6, from z = 3 up through the crest), 3 socket "s1" (cone, axis x = 5, y = 6, crest radius
  1.5 mm at z = 10, apex radius 0.75 mm at z = 4), 4 socket "s2" (axis x = 11, y = 6, 1.3 mm to 0.7 mm, apex z = 5).
The NIfTI file is written with the standard library and numpy only (nibabel reads it in socket_from_masks.py).

Usage: python3 make_mask_labels.py <out_dir>
"""
import gzip
import json
import os
import struct
import sys

import numpy as np

SP = 0.2                      # voxel size (mm)
SHAPE = (81, 61, 71)          # 16 x 12 x 14 mm
SOCKETS = [dict(name="s1", label=3, axis=(5.0, 6.0), z_crest=10.0, z_apex=4.0, r_crest=1.5, r_apex=0.75),
           dict(name="s2", label=4, axis=(11.0, 6.0), z_crest=10.0, z_apex=5.0, r_crest=1.3, r_apex=0.7)]


def labels():
    x, y, z = (SP * np.arange(n) for n in SHAPE)
    X, Y, Z = np.meshgrid(x, y, z, indexing="ij")
    L = np.zeros(SHAPE, np.uint8)
    L[(Y >= 1.5) & (Y <= 10.5) & (Z <= 10.0)] = 1
    L[((X - 8.0) ** 2 + (Y - 6.0) ** 2 <= 0.9 ** 2) & (Z >= 3.0) & (Z <= 12.0)] = 2
    for s in SOCKETS:
        t = (s["z_crest"] - Z) / (s["z_crest"] - s["z_apex"])           # 0 at the crest, 1 at the apex
        r = s["r_crest"] + (s["r_apex"] - s["r_crest"]) * t
        cx, cy = s["axis"]
        L[((X - cx) ** 2 + (Y - cy) ** 2 <= r ** 2) & (t >= 0) & (t <= 1)] = s["label"]
    return L


def write_nifti(path, a, sp):
    """NIfTI-1 single file (.nii.gz): 348-byte header, 4 empty extension bytes, data in x-fastest order."""
    h = bytearray(352)
    struct.pack_into("<i", h, 0, 348)                                   # sizeof_hdr
    h[38:39] = b"r"                                                     # regular
    struct.pack_into("<8h", h, 40, 3, *a.shape, 1, 1, 1, 1)             # dim
    struct.pack_into("<hhh", h, 70, 2, 8, 0)                            # datatype uint8, bitpix, slice_start
    struct.pack_into("<8f", h, 76, 1.0, sp, sp, sp, 1, 1, 1, 1)         # pixdim (qfac 1)
    struct.pack_into("<fff", h, 108, 352.0, 1.0, 0.0)                   # vox_offset, scl_slope, scl_inter
    h[123] = 2                                                          # xyzt_units: mm
    h[148:148 + 48] = b"SilicoGraft synthetic labels, no patient data".ljust(48, b"\0")
    struct.pack_into("<hh", h, 252, 0, 1)                               # qform_code 0, sform_code 1 (scanner)
    struct.pack_into("<4f", h, 280, sp, 0, 0, 0)                        # srow_x
    struct.pack_into("<4f", h, 296, 0, sp, 0, 0)                        # srow_y
    struct.pack_into("<4f", h, 312, 0, 0, sp, 0)                        # srow_z
    h[344:348] = b"n+1\0"                                               # magic
    with gzip.GzipFile(path, "wb", mtime=0) as f:                       # mtime 0: the same bytes every time
        f.write(bytes(h))
        f.write(np.ascontiguousarray(a).tobytes(order="F"))


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    L = labels()
    write_nifti(os.path.join(out, "labels.nii.gz"), L, SP)
    S = {"labels": {"soft": 0, "bone": 1, "tooth": 2},
         "sockets": [{"name": s["name"], "label": s["label"], "crest": [s["axis"][0], s["axis"][1], s["z_crest"]],
                      "apex": [s["axis"][0], s["axis"][1], s["z_apex"]]} for s in SOCKETS]}
    json.dump(S, open(os.path.join(out, "sockets.json"), "w"), indent=1)
    counts = {int(k): int(v) for k, v in zip(*np.unique(L, return_counts=True))}
    print(f"labels {SHAPE} at {SP} mm, voxels per label {counts}")


if __name__ == "__main__":
    main()
