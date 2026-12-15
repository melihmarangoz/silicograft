#!/bin/bash
# Build the SilicoGraft core model for one mesh (core/README.md, "Build").
# Usage: core/build.sh <mesh_dir> <binary> [extra g++ flags...]
#   <mesh_dir> holds model_info.h (dental mesh) or model_bilgi.h (long-bone mesh); the binary is built for it.
#   Extra flags are the old compile-time options, e.g. -DNUMBER_ITERATIONS_OVERRIDE=182, -DRAW_WRITE_INTERVAL=1,
#   -DCLAES_HEIGELE_BASMA_POZITIF, -DFORCE_STIMULUS=2, -DSG_UPSTREAM_COUNTING, -DFARFIELD_STRAIN=1.5e-4.
# The run scripts build with it by default (dental/tools/prepare_run.sh, long_bone/araclar/kosu_hazirla.sh);
# SG_CORE=0 there builds the legacy copies (dental/src, long_bone/src), only in a checkout that has them (commit 460bb35).
#
# Usage: core/build.sh --record <tree> [extra g++ flags...]
#   Prints the build record of a build of <tree> (core/src, or the legacy dental/src or long_bone/src) with those
#   flags: source tree, commit and whether the checkout differs from it, compiler, compile flags and the CalculiX
#   version on PATH. The run scripts append it to build_info.txt / derleme_bilgisi.txt after their own lines.
set -e
CORE="$(cd "$(dirname "$0")" && pwd)"
# -ffp-contract=off: without it g++ may join a * b + c into one fused operation (FMA) where the target CPU has it. That
# changes the last bit of geometry values and, through one changed cell rule, the whole run (core/regression/README.md).
# The default target of Ubuntu's g++ differs between machines (x86-64, or x86-64-v3 with FMA), so it is set here.
CXXFLAGS=(-O2 -std=c++17 -ffp-contract=off -w)   # the legacy builds in the run scripts use the same flags

if [ "${1:-}" = --record ]; then
  [ $# -ge 2 ] || { echo "usage: $0 --record <core/src|dental/src|long_bone/src> [g++ flags...]"; exit 2; }
  TREE="$2"; shift 2
  ROOT="$(cd "$CORE/.." && pwd)"
  case "$TREE" in
    core/src) echo "tree: core/src" ;;
    dental/src|long_bone/src) echo "tree: legacy $TREE" ;;
    *) echo "STOP: unknown source tree $TREE" >&2; exit 2 ;;
  esac
  # --no-optional-locks: builds may run side by side; git status must not take the index lock
  if C="$(git -C "$ROOT" rev-parse HEAD 2>/dev/null)"; then
    S="$(git -C "$ROOT" --no-optional-locks status --porcelain --untracked-files=no 2>/dev/null || true)"
    U="$(git -C "$ROOT" --no-optional-locks status --porcelain --untracked-files=all -- "$TREE" 2>/dev/null || true)"
    if [ -n "$S$U" ]; then echo "commit: $C dirty"; else echo "commit: $C clean"; fi
  else
    echo "commit: unknown (not a git checkout)"
  fi
  echo "compiler: $(g++ --version 2>/dev/null | head -1 || true)"
  echo "compile flags: ${CXXFLAGS[*]}${*:+ $*}"
  if command -v ccx > /dev/null 2>&1; then
    # in an empty folder: a CalculiX without -v reads it as a job name and may write files
    T="$(mktemp -d)"
    V="$(cd "$T" && timeout 10 ccx -v 2>&1 < /dev/null | grep -m1 -v '^[[:space:]]*$' || true)"
    [ -d "$T" ] && rm -rf -- "$T"
    echo "ccx: ${V:-no version line}"
  fi
  exit 0
fi

[ $# -ge 2 ] || { echo "usage: $0 <mesh_dir> <binary> [g++ flags...]"; exit 2; }
MESH="$(cd "$1" && pwd)"; BIN="$2"; shift 2
if [ -f "$MESH/model_info.h" ] && [ -f "$MESH/model_bilgi.h" ]; then
  echo "STOP: $MESH holds both model_info.h and model_bilgi.h"; exit 1
fi
[ -f "$MESH/model_info.h" ] || [ -f "$MESH/model_bilgi.h" ] || { echo "STOP: no model_info.h or model_bilgi.h in $MESH"; exit 1; }
g++ "${CXXFLAGS[@]}" -I"$MESH" "$@" "$CORE"/src/*.cpp -o "$BIN"
