#!/bin/bash
# Tools on a fresh Ubuntu machine (a container or a VM; uses sudo). Installs
# CalculiX 2.21, g++ and gmsh. Usage: core/tools/setup_tools.sh
set -e
sudo apt-get update -qq
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq calculix-ccx g++ make bc time python3-venv \
  libglu1-mesa libxcursor1 libxinerama1 libxft2 > /dev/null
[ -x ~/venv/bin/python ] || python3 -m venv ~/venv
~/venv/bin/pip install -q gmsh meshio numpy
ccx -v 2>&1 | head -3 || true
g++ --version | head -1
~/venv/bin/python -c "import gmsh, meshio, numpy; print('gmsh', gmsh.__version__, 'numpy', numpy.__version__)"
