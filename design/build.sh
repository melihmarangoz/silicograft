#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
export TMPDIR="$PWD/design/work"
mkdir -p site/tr site/js
design/work/node site/src/pages.mjs
python3 design/bake/sites.py
python3 - <<'PY'
from PIL import Image
from pathlib import Path
for src,dest in [('end','section'), ('start','start'), ('empty','empty'), ('graft','graft')]:
    pixels = Path(f'design/work/{src}.raw').read_bytes()
    Image.frombytes('RGBA',(256,448) if src in ('empty','graft') else (500,950),pixels).save(f'site/assets/{dest}.webp',quality=81)
PY
design/work/node design/work/node_modules/esbuild/bin/esbuild site/src/landing.js site/src/data.js site/src/dental-data.js --bundle --minify --target=es2022 --outdir=site/js
design/work/node design/preview.mjs
python3 design/bake/pack-jaw.py
design/work/node site/src/scope/pages.mjs
design/work/node design/work/node_modules/esbuild/bin/esbuild site/src/scope/scope.js --bundle --minify --target=es2022 --outfile=site/js/scope.js
design/work/node design/work/node_modules/esbuild/bin/esbuild site/src/scope/worker.js --bundle --minify --target=es2022 --outfile=site/js/scope-worker.js
