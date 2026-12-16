#!/bin/bash
# Optional offline art build. Page builds use the finished textures in site/assets.
set -eu
cd "$(dirname "$0")/../.."
export EGL_PLATFORM=surfaceless MESA_SHADER_CACHE_DISABLE=true TMPDIR="$PWD/design/work"
design/work/node design/bake/noise.cjs
python3 design/bake/trace.py 500 800 2 depth
python3 design/bake/trace.py 1000 1600 72 base
python3 design/bake/trace.py 1360 1360 52 patchHD
python3 design/bake/trace.py 520 520 36 patchhealed
python3 design/bake/trace.py 1280 832 48 cavern
python3 design/bake/trace.py 968 968 72 throat
python3 design/bake/resolve.py
python3 design/bake/sinter.py
bash design/bake/ceramic.sh
