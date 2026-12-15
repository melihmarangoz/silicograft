"""Synthetic implant for the implant case of core/regression/run_regression_extra.sh.

Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE).

Writes <mesh>/implant_mask.raw (uint8 per lattice point, 1 = implant): a vertical cylinder of radius --radius mm on
the axis --axis X Y, from --top mm down --length mm. The defaults fit the idealized socket of
dental/geometry/socket_geometry.py (axis x = y = 0, crest z = 0); for the synthetic mask model use the axis and crest
of a socket of make_mask_labels.py. With radius 1.0 mm some socket elements (0.8 mm cubes or tetrahedra) lie wholly
inside it, so the model's "element all implant" path (implant_E) runs as well as the mixed elements.

Usage: python3 make_implant_mask.py <mesh_dir> [--radius 1.0] [--length 6] [--axis 0 0] [--top 0]
"""
import argparse
import os
import re

import numpy as np

p = argparse.ArgumentParser()
p.add_argument("mesh")
p.add_argument("--radius", type=float, default=1.0)
p.add_argument("--length", type=float, default=6.0)
p.add_argument("--axis", type=float, nargs=2, default=[0.0, 0.0])
p.add_argument("--top", type=float, default=0.0)
a = p.parse_args()

info = open(os.path.join(a.mesh, "model_info.h")).read()


def val(name):
    m = re.search(rf"\b{name}\s*=?\s*\(?\s*([-0-9.eE+]+)", info)
    if not m:
        raise SystemExit(f"{name} not found in model_info.h")
    return float(m.group(1))


LX, LY, LZ = int(val("LATTICE_X")), int(val("LATTICE_Y")), int(val("LATTICE_Z"))
ox, oy, oz = val("LATTICE_ORIGIN_X"), val("LATTICE_ORIGIN_Y"), val("LATTICE_ORIGIN_Z")
h = 0.1                                   # lattice spacing (CELL_DIAMETER)
X, Y, Z = np.meshgrid(ox + h * np.arange(LX), oy + h * np.arange(LY), oz + h * np.arange(LZ), indexing="ij")
m = ((X - a.axis[0]) ** 2 + (Y - a.axis[1]) ** 2 <= a.radius ** 2) & (Z <= a.top) & (Z >= a.top - a.length)
m.astype(np.uint8).tofile(os.path.join(a.mesh, "implant_mask.raw"))
init = np.fromfile(os.path.join(a.mesh, "lattice_init.raw"), dtype=np.uint8).reshape(LX, LY, LZ)
print(f"implant: {int(m.sum())} lattice points, {int((m & (init == 0)).sum())} of them in the socket")
