#!/usr/bin/env bash
# package.sh - the release: dist/NGVR-VERSION.zip for players and dist/NGVR-VERSION-source.zip, the GPL's source for it.
#   Takes build/Release as it stands (run ./build.sh first) and refuses one older than its source, or holding a private path.
#   NGVR_WEAPONS  the holds that ship as NGVR-Weapons.ini (default: the game's own copy, less the grips taught by hand)
#   NGVR_DXVK     the folder with NGVR's DXVK for Proton (default: ~/dxvk-ngvr)
set -euo pipefail   # so no grep -q at a pipe's end: it stops early, and the pipe counts as failed
cd "$(dirname "$(readlink -f "$0")")/.."
B=build/Release
GAME="${NGVR_GAME:-$(sed -n 's/^GAME="${NGVR_GAME:-\(.*\)}"$/\1/p' build.sh)}"
WEAPONS="${NGVR_WEAPONS:-$GAME/Data/F4SE/Plugins/NGVR-Weapons.ini}"
DXVK="${NGVR_DXVK:-$HOME/dxvk-ngvr}"
V="$(sed -n 's/^project(NGVR VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)$(sed -n 's/^set(NGVR_VERSION_LABEL "\(.*\)").*/\1/p' CMakeLists.txt)"
N="NGVR-$V"; OUT="$PWD/dist"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
no() { echo "package: $*" >&2; exit 1; }

[ "$(cmake --build "$B" 2>&1 | tail -1)" = "ninja: no work to do." ] || no "build/Release isn't up to date: run ./build.sh"
for d in NGVR NGVR-WeaponMods NGVR-LoadsOfAmmo; do
  strings -n 6 "$B/$d.dll" | grep -F -- "$V" > /dev/null || no "$d.dll isn't $V"
done

P="$T/$N"; IN="$P/Game folder/Data/F4SE/Plugins"; O="$P/Optional"
mkdir -p "$IN"
cp "$B/NGVR.dll" NGVR.ini "$IN/"
python3 -I - "$WEAPONS" "$IN/NGVR-Weapons.ini" <<'PY'
import sys
head, out, block = [], [], []
def flush():
    if any('=' in l and l[0] not in ';#' for l in block): out.extend(block)
for l in open(sys.argv[1], encoding='utf-8'):
    if l.startswith('['):
        flush(); block = [l]
    elif not block: continue
    elif not l.startswith('sGrip'): block.append(l)
flush()
head = ['; NGVR-Weapons.ini - how each weapon, magazine, round and throwable sits in the hand, one section per item: plugin|id.\n',
        '; NGVR writes here what you teach it in the game (GUIDE.md, "Adjusting how things sit in your hand"). Keep your own copy of this\n',
        '; file when you update NGVR. Delete a section to go back to how the game holds that item.\n']
open(sys.argv[2], 'w', encoding='utf-8').writelines(head + out)
PY
cp extern/openvr/bin/win64/openvr_api.dll "$P/Game folder/"
cp docs/GUIDE.md "$P/"; cp LICENSE "$P/LICENSE.txt"; cp docs/THIRD-PARTY.txt "$P/"
for m in "Weaponsmith Extended 2:WeaponMods" "Loads of Ammo:LoadsOfAmmo"; do
  D="$O/Patch for ${m%%:*}/Data/F4SE/Plugins"; mkdir -p "$D"; cp "$B/NGVR-${m##*:}.dll" "$D/"
done
D="$O/Linux (Proton) foveated shading"; mkdir -p "$D"
cp "$DXVK/build.w64/src/d3d11/d3d11.dll" "$DXVK/build.w64/src/dxgi/dxgi.dll" "$D/"; cp "$DXVK/src/LICENSE" "$D/DXVK-LICENSE.txt"
cp tools/dxvk/dxvk.conf "$D/"

S="$T/$N-source"; mkdir -p "$S"
{ git ls-files -- CMakeLists.txt LICENSE build.sh NGVR.ini NGVR-dev.ini .gitignore .gitmodules cmake src api patches tests markers docs/API.md docs/UPSTREAM.tsv \
    tools/comments.py tools/devini.py tools/svgshape.py tools/dxvk extern/openxr extern/streamline
  git ls-files --others --exclude-standard -- cmake src api patches tests markers docs/GUIDE.md docs/THIRD-PARTY.txt tools/package.sh tools/dxvk
  ls docs/GUIDE.md docs/THIRD-PARTY.txt tools/package.sh tools/dxvk/dxvk.conf; } | sort -u > "$T/list"
tar -cf - -T "$T/list" | tar -xf - -C "$S"
tar -cf - --exclude=.git extern/commonlibf4 extern/openvr/{LICENSE,README.md,headers,lib/win64,bin/win64} | tar -xf - -C "$S"
sed -i 's#^GAME="${NGVR_GAME:-.*}"$#GAME="${NGVR_GAME:-}"#' "$S/build.sh"

# what must never leave: the builder's own paths and name, the game's own files, NVIDIA's DLLs, test notes in what players read
bad="$(grep -rIliE "/home/$USER|/run/[m]edia/|/mnt/[6]00|\\\\home\\\\$USER|\b$USER\b" "$T/$N" "$S" || true)"
for f in $(find "$T/$N" -name '*.dll' -printf '%p\n' | tr ' ' '?'); do
  { strings -n 5 "$f"; strings -n 5 -el "$f"; } | grep -iE "home.$USER|/run/[m]edia/|\b$USER\b" > /dev/null && bad="$bad $f"
done
[ -z "$bad" ] || no "a private path or name in: $bad"
grep -rIliE --exclude=LICENSE.txt --exclude=DXVK-LICENSE.txt 'claude|play test|the user\b|batch-[0-9]' "$T/$N" && no "a test note in what players read" || true
find "$T/$N" "$S" \( -name 'sl.*.dll' -o -name 'nvngx*.dll' -o -name 'text.asm' -o -name '*.ba2' -o -name '*.esm' -o -name 'HANDOFF*' \) | grep . && no "a file that can't be shared" || true

mkdir -p "$OUT"; rm -f "$OUT/$N.zip" "$OUT/$N-source.zip"
(cd "$T" && zip -qr9 "$OUT/$N.zip" "$N") & a=$!
(cd "$T" && zip -qr9 "$OUT/$N-source.zip" "$N-source") & b=$!
wait $a; wait $b
(cd "$OUT" && sha256sum "$N.zip" "$N-source.zip" | tee "$N.sha256")
ls -la "$OUT"
