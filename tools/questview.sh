#!/usr/bin/env bash
# questview.sh [left|right|both] [HEIGHT] - a live window of what the Quest's own display shows, over adb. Works whatever ALVR's
# mode: SteamVR's mirror gets no texture under ALVR's Direct Mode, so vrview shows nothing there. The picture is after the lens
# warp, about a quarter of a second behind, and the encoding runs on the headset. Needs adb and ffplay. Ctrl-C quits.
set -uo pipefail
EYE=${1:-left} H=${2:-900}
case "$EYE" in
    left)  CROP="crop=iw/2:ih:0:0," ;;
    right) CROP="crop=iw/2:ih:iw/2:0," ;;
    both)  CROP="" ;;
    *) echo "usage: questview.sh [left|right|both] [height]" >&2; exit 2 ;;
esac
trap 'exit 0' INT TERM
while :; do   # screenrecord stops by itself after three minutes
    adb exec-out screenrecord --bit-rate 12000000 --output-format=h264 - 2>/dev/null |
        ffplay -loglevel error -fflags nobuffer -flags low_delay -framedrop -probesize 32 -sync ext \
            -vf "${CROP}scale=-2:$H" -window_title "Quest display ($EYE)" -autoexit -f h264 - || exit 0
    adb get-state >/dev/null 2>&1 || { echo "questview: headset gone" >&2; exit 1; }
done
