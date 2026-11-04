#!/usr/bin/env bash
# questshot.sh OUT.png - what the Quest's own display shows right now, over adb: both eyes after lens warp, system panels
# and dialogs included. This is the only proof a picture reaches the headset. SteamVR's mirror (tools/vrview in ../vmshare)
# gets no texture under ALVR's Direct Mode (GetMirrorTextureGL returns 102), and ALVR v21 dropped its CaptureFrame request.
set -euo pipefail
OUT=${1:?output file}
adb exec-out screencap -p > "$OUT"
[ -s "$OUT" ] || { echo "no picture from adb (headset on USB, debugging allowed?)" >&2; exit 1; }
echo "$OUT"
