#!/usr/bin/env bash
# dumpsheet.sh NAME [WIDTH] - montage the BMPs in the game's NGVR-dumps folder into shots/dumps/NAME-sheet.png,
# each labelled with its file name, in the order world, post, after*, left, right, rt*, present.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
NAME="${1:?name}"; W="${2:-300}"
D="${NGVR_GAME:-/run/media/callum/gam/steamapps/common/Fallout 4}/Data/F4SE/Plugins/NGVR-dumps"
OUT="shots/dumps/$NAME"; mkdir -p "$OUT"
list=()
for f in "$D"/world.bmp "$D"/post.bmp "$D"/after*.bmp "$D"/left.bmp "$D"/right.bmp "$D"/rt*.bmp "$D"/present.bmp; do
    [ -f "$f" ] || continue
    n=$(basename "$f" .bmp)
    magick "$f" -resize "${W}x" -gravity north -pointsize 22 -fill yellow -annotate +0+0 "$n" "$OUT/$n.png"
    list+=("$OUT/$n.png")
done
[ ${#list[@]} -gt 0 ] || { echo "no dumps in $D" >&2; exit 1; }
magick montage "${list[@]}" -tile 4x -geometry +4+4 "shots/dumps/$NAME-sheet.png"
echo "shots/dumps/$NAME-sheet.png (${#list[@]} images)"
