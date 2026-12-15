#!/bin/bash
# Usage: dental/tools/prepare_run.sh <mesh_dir> <run_dir> [extra g++ flags...]
# Builds the socket model against the mesh's model_info.h and copies what a run needs into <run_dir>.
# Useful flags: -DFARFIELD_STRAIN=3e-4 (default), -DFORCE_STIMULUS=2 (biology-only baseline),
# -DSG_UPSTREAM_COUNTING (upstream integer truncation), -DSG_COVER_GUIDES, -DCLAES_HEIGELE_BASMA_POZITIF,
# -DNUMBER_ITERATIONS_OVERRIDE=N.
# Builds the shared core (core/src, core/build.sh). SG_CORE=0 builds the legacy copy dental/src instead, which exists
# only in a checkout of commit 460bb35 since 2026-11-29 (core/regression/README.md): the regression reference.
# <run_dir>/build_info.txt: flags, mesh, "code: core/src" for a core build, source, then the record of
# core/build.sh --record (tree, commit, compiler, compile flags, ccx version).
set -e
DENTAL="$(cd "$(dirname "$0")/.." && pwd)"
case "${SG_CORE:-1}" in
  1) TREE=core/src ;;
  0) TREE=dental/src ;;
  *) echo "STOP: SG_CORE must be 1 (core/src, the default) or 0 (legacy dental/src), not '$SG_CORE'"; exit 1 ;;
esac
BUILD="$DENTAL/../core/build.sh"
[ "$TREE" = core/src ] || [ -d "$DENTAL/src" ] || { echo "STOP: dental/src was removed on 2026-11-29; SG_CORE=0 works only in a checkout of commit 460bb35 (core/regression/README.md)"; exit 1; }
[ -x "$BUILD" ] || { echo "STOP: $BUILD not found (run from a full checkout; SG_CORE=0 only for the regression)"; exit 1; }
MESH="$(cd "$1" && pwd)"; RUN="$2"; shift 2
[ -e "$RUN" ] && { echo "STOP: $RUN already exists"; exit 1; }
mkdir -p "$RUN"; RUN="$(cd "$RUN" && pwd)"
if [ "$TREE" = core/src ]; then
  "$BUILD" "$MESH" "$RUN/mechanobio" "$@"
else
  g++ -O2 -std=c++17 -ffp-contract=off -w -I"$MESH" "$@" "$DENTAL"/src/*.cpp -o "$RUN/mechanobio"
fi
cp "$MESH"/model_template.inp "$MESH"/node_file.txt "$MESH"/element_file.txt "$MESH"/model_info.h \
   "$MESH"/lattice_init.raw "$MESH"/mesh_summary.json "$RUN"/
cp "$DENTAL"/tools/run.sh "$RUN"/
for f in zone_map.raw zone_names.txt graft_mask.raw socket_map.raw implant_mask.raw; do [ -f "$MESH/$f" ] && cp "$MESH/$f" "$RUN"/; done  # models from masks
{ echo "flags: $*"; echo "mesh: $MESH"; [ "$TREE" = core/src ] && echo "code: core/src"; echo "source: ${SG_SOURCE:-$(cd "$DENTAL" && git rev-parse --short HEAD 2>/dev/null || echo unknown)}"
  "$BUILD" --record "$TREE" "$@"; } > "$RUN/build_info.txt"
echo "Ready: $RUN ($*)"
