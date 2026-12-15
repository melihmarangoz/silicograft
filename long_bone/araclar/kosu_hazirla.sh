#!/bin/bash
# Kullanim: araclar/kosu_hazirla.sh <ag_klasoru> <kosu_klasoru> [orijinal|claes] [ek g++ bayraklari...]
# Kosu klasorunu olusturur, programi ag klasorundeki model_bilgi.h ile derler, gerekli dosyalari kopyalar.
# Builds the shared core (core/src, core/build.sh). SG_CORE=0 builds the legacy copy long_bone/src instead, which
# exists only in a checkout of commit 460bb35 since 2026-11-29 (core/regression/README.md): the regression
# reference.
# <kosu_klasoru>/derleme_bilgisi.txt: first line "isaret=... bayraklar=... [kod=core/src]" (read by
# hucre3b_veri.py, film_export.py, site_stages.py), then the record of core/build.sh --record (tree, commit,
# compiler, compile flags, ccx version as run.sh sees it after ortam.sh).
set -e
PROJE="$(cd "$(dirname "$0")/.." && pwd)"
case "${SG_CORE:-1}" in
  1) AGAC=core/src ;;
  0) AGAC=long_bone/src ;;
  *) echo "STOP: SG_CORE must be 1 (core/src, the default) or 0 (legacy long_bone/src), not '$SG_CORE'"; exit 1 ;;
esac
DERLE="$PROJE/../core/build.sh"
[ "$AGAC" = core/src ] || [ -d "$PROJE/src" ] || { echo "STOP: long_bone/src was removed on 2026-11-29; SG_CORE=0 works only in a checkout of commit 460bb35 (core/regression/README.md)"; exit 1; }
[ -x "$DERLE" ] || { echo "STOP: $DERLE not found (run from a full checkout; SG_CORE=0 only for the regression)"; exit 1; }
AG="$(cd "$1" && pwd)"; KOSU="$2"; ISARET="${3:-orijinal}"; shift 3 || shift $#
[ -e "$KOSU" ] && { echo "DUR: $KOSU zaten var"; exit 1; }
mkdir -p "$KOSU"; KOSU="$(cd "$KOSU" && pwd)"
BAYRAK=""
[ "$ISARET" = "claes" ] && BAYRAK="-DCLAES_HEIGELE_BASMA_POZITIF"
if [ "$AGAC" = core/src ]; then
  "$DERLE" "$AG" "$KOSU/mechanobio" $BAYRAK "$@"
else
  g++ -O2 -std=c++17 -ffp-contract=off -w -I"$AG" $BAYRAK "$@" "$PROJE"/src/*.cpp -o "$KOSU/mechanobio"
fi
cp "$AG"/model_sablon.inp "$AG"/node_file.txt "$AG"/element_file.txt "$AG"/model_bilgi.h "$KOSU"/
cp "$PROJE"/araclar/run.sh "$PROJE"/araclar/ortam.sh "$KOSU"/
echo "isaret=$ISARET bayraklar=$BAYRAK $*$([ "$AGAC" = core/src ] && echo " kod=core/src")" > "$KOSU/derleme_bilgisi.txt"
( . "$PROJE/araclar/ortam.sh" 2>/dev/null || true; "$DERLE" --record "$AGAC" $BAYRAK "$@" ) >> "$KOSU/derleme_bilgisi.txt"
echo "Hazir: $KOSU  (isaret: $ISARET)"
