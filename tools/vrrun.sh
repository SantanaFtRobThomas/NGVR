#!/usr/bin/env bash
# vrrun.sh NAME [KEY=VALUE ...] - tools/testrun.sh against the real headset, sampling the headset's own display every 15 s
# once the world renders. Captures go to shots/vr/NAME/, the testrun's dumps to shots/dumps/NAME/. Needs SteamVR and ALVR
# streaming, and the headset on adb. The room must be lit: in the dark the Quest loses tracking, puts up its "Finding
# position in room" dialog and pauses ALVR, so nothing reaches the display whatever the game does.
set -uo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
NAME="${1:?name}"; shift
L="/run/media/callum/gam/steamapps/compatdata/377160/pfx/drive_c/users/steamuser/Documents/My Games/Fallout4/F4SE/NGVR.log"
OUT="shots/vr/$NAME"; mkdir -p "$OUT" logs; rm -f "$OUT"/*
top() { adb shell 'dumpsys activity activities' 2>/dev/null | grep -E 'topResumedActivity' | grep -v -E 'FocusPlaceholder|clearactivity' | head -1 | sed -E 's/.*u0 ([^ }]*).*/\1/'; }
echo "headset on top: $(top)"
./tools/testrun.sh "$NAME" bFakeHeadset=0 fQuitAfterSeconds=60 "$@" > "logs/vrrun-$NAME.out" 2>&1 &
TR=$!
sleep 3   # testrun removes the last run's log first
n=0
while kill -0 $TR 2>/dev/null; do
    if grep -q 'world renders [1-9]' "$L" 2>/dev/null && [ $n -lt 4 ]; then
        n=$((n+1))
        ./tools/questshot.sh "$OUT/quest$n.png" >/dev/null && magick "$OUT/quest$n.png" -resize 1100x "$OUT/quest$n-small.png"
        echo "quest$n: top $(top)"
        sleep 14
    fi
    sleep 1
done
wait $TR
cut -c1-220 "logs/vrrun-$NAME.out"
grep -E 'openvr: (VR_Init|Oculus|Submit)' "$L" | cut -c30-200
tail -14 ~/.local/share/Steam/logs/vrcompositor.txt | grep -E 'Total\.\.|Game Info' | cut -c26-130
ls "$OUT" | tr '\n' ' '; echo
