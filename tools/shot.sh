#!/usr/bin/env bash
# shot.sh [NAME] - capture the running game's window alone (WM_CLASS steam_app_377160) into shots/NAME.png and a
# 900-wide shots/NAME-small.png. Needs ImageMagick and the X display the game is on.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
NAME="${1:-shot-$(date +%H%M%S)}"
export DISPLAY="${DISPLAY:-:0}"
if [ -z "${XAUTHORITY:-}" ]; then XA=$(ls /run/user/1000/xauth_* 2>/dev/null | head -1); [ -n "$XA" ] && export XAUTHORITY="$XA"; fi
mkdir -p shots
for w in $(xprop -root _NET_CLIENT_LIST | grep -o '0x[0-9a-f]*'); do
    if xprop -id "$w" WM_CLASS 2>/dev/null | grep -q steam_app_377160; then
        import -window "$w" "shots/$NAME.png"
        magick "shots/$NAME.png" -resize 900x "shots/$NAME-small.png"
        echo "shots/$NAME.png"; exit 0
    fi
done
echo "no game window" >&2; exit 1
