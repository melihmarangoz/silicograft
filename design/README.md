# Building the web site

`bash design/build.sh` writes the pages (English and Turkish), the scripts in `site/js/`, the stills and the packed meshes
from `site/src/` and `site/data/`. `design/work/node design/test.mjs` runs the tests.

The build needs, in the git-ignored folder `design/work/`:
- `node`: a link to Node.js 22
- `node_modules/esbuild`: esbuild

and Python 3 with Pillow and NumPy. `design/bake/` holds the scripts that made the textures and pictures; they are not
part of the normal build.
