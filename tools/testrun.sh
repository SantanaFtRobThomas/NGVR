#!/usr/bin/env bash
# testrun.sh NAME [KEY=VALUE ...] - one unattended run of the game with NGVR, for comparisons.
#   Resets the installed NGVR.ini from the repo copy (or from the file BASEINI names, as a user's own INI), applies the KEY=VALUE
#   overrides (a key in several sections is written Section.KEY),
#   launches the game, takes a window shot 27 s after the startup commands ran, waits for the game to quit itself,
#   then saves the frame dumps (if iDumpFrame was set) and the shot under shots/dumps/NAME/ and prints the timing lines.
#   Defaults: fake headset, coc SanctuaryExt with clear weather, quit after 40 s, dump at frame 600.
#   The game runs in a private nested session (tools/nested-run.sh) with its sound on a null sink, unless
#   NGVR_NESTED=0. The installed INI goes back to the repo's defaults on exit, so a later launch is never in test mode.
set -uo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
NAME="${1:?name}"; shift
GAME="${NGVR_GAME:-/run/media/callum/gam/steamapps/common/Fallout 4}"
INI="$GAME/Data/F4SE/Plugins/NGVR.ini"
L="/run/media/callum/gam/steamapps/compatdata/377160/pfx/drive_c/users/steamuser/Documents/My Games/Fallout4/F4SE/NGVR.log"
D="$GAME/Data/F4SE/Plugins/NGVR-dumps"
OUT="shots/dumps/$NAME"
pgrep -f '^Z:.*Fallout4\.exe' >/dev/null && { echo "the game is already running" >&2; exit 1; }
# With no Steam client, Proton's steam.exe starts one inside the nested session and the game never comes up. After a reboot, start Steam first.
pgrep -x steam >/dev/null || { echo "Steam isn't running: start it on the desktop first, as 'steam -silent'" >&2; exit 1; }
# The game's Steam overlay connects to SteamVR when it's up, and asks it to start its compositor when none is running. On 2026-11-13
# the compositor had crashed on a display change; the start two runs asked for failed to make ALVR's textures, and ALVR's error came up
# (fic1, fic0). Runs gh5 to gh8 did the same on 2026-11-10. SteamVR with no compositor is the user's to sort out. With SteamVR down,
# runs leave it down (19 runs on 2026-11-12).
if pgrep -x vrserver >/dev/null && ! pgrep -x vrcompositor >/dev/null; then
    echo "SteamVR is up without its compositor: a run would ask it to start one. Leave it to the user." >&2; exit 1
fi
# Made after the checks, so a refused run leaves no folder behind to take its name.
mkdir -p "$OUT" logs
cp "${BASEINI:-NGVR.ini}" "$INI" || exit 1
# Developers' settings (NGVR-dev.ini) aren't in the shipped INI: added at their defaults, so set_key below can set them.
python3 -I tools/devini.py merge "$INI" || exit 1
# The INI as the game left it is kept with the run, since NGVR can save settings into it (NGVR.ini.after, beside NGVR.ini.before).
restore_ini() { [ -f "$OUT/NGVR.ini.before" ] && cp "$INI" "$OUT/NGVR.ini.after"; cp NGVR.ini "$INI"; }
trap restore_ini EXIT
set_key() {   # KEY or Section.KEY; a bare key found in more than one section stops the run, since it would change them all. So does a key NGVR.ini doesn't have, which sed would quietly skip.
    local v; v=$(printf '%s' "$2" | sed -e 's/[\\&|]/\\&/g')   # a value may hold | or &, which sed below would read as its own
    case "$1" in
        *.*) # grep -c reads it all: -q would stop at the match and, with pipefail, sed's broken pipe would fail a key that's there (run hb1)
             [ "$(sed -n "/^\[${1%.*}\]/,/^\[/p" "$INI" | grep -c "^${1##*.}=")" -gt 0 ] || { echo "NGVR.ini has no $1: the run would ignore it" >&2; exit 2; }
             sed -i "/^\[${1%.*}\]/,/^\[/ s|^${1##*.}=.*|${1##*.}=$v|" "$INI" ;;
        *) [ "$(grep -c "^$1=" "$INI")" -eq 0 ] && { echo "NGVR.ini has no $1: the run would ignore it" >&2; exit 2; }
           [ "$(grep -c "^$1=" "$INI")" -gt 1 ] && { echo "$1 is in more than one section: say Section.$1" >&2; exit 2; }
           sed -i "s|^$1=.*|$1=$v|" "$INI" ;;
    esac
}
set_key bFakeHeadset 1
set_key sStartupCommands 'coc SanctuaryExt'
set_key sLoadedCommands 'fw 2B52A'
set_key fQuitAfterSeconds 40
set_key iDumpFrame 600
for kv in "$@"; do set_key "${kv%%=*}" "${kv#*=}"; done
rm -f "$OUT/NGVR.ini.before" "$OUT/NGVR.ini.after"; cp "$INI" "$OUT/NGVR.ini.before"
grep -E '^(bFakeHeadset|bStereo|bUseEyeFrustum|iDumpFrame|sStartupCommands|sBackend)=' "$INI" | tr '\n' ' '; echo
./tools/keeplog.sh   # a play session's log to logs/play/ before it goes
rm -f "$L"; rm -f "$D"/*.bmp "$D"/eye*-depth.raw "$D"/eye*-aodepth.raw "$D"/eye*-motion.raw "$D"/eye*-camera.txt 2>/dev/null
NESTED_ENV="$PWD/logs/.nested-$NAME.env"; rm -f "$NESTED_ENV"
if [ "${NGVR_NESTED:-1}" = 1 ]; then
    NGVR_NESTED_ENV="$NESTED_ENV" setsid ./tools/nested-run.sh "$PWD/tools/launch_fo4.sh" > "logs/launch-$NAME.out" 2>&1 < /dev/null &
else
    ./tools/launch_fo4.sh > "logs/launch-$NAME.out" 2>&1 &
fi
shot=0; seen=0
for i in $(seq 1 240); do
    if [ $shot = 0 ] && grep -q "stereo: dumped" "$L" 2>/dev/null; then sleep 1; ( [ -f "$NESTED_ENV" ] && { set -a; . "$NESTED_ENV"; set +a; }; ./tools/shot.sh "$NAME-window" ) >/dev/null 2>&1 && shot=1; fi
    grep -q 'debug: .*quitting' "$L" 2>/dev/null && break
    # A game that's gone without saying it's quitting has crashed: don't wait out the rest.
    if pgrep -f '^Z:.*Fallout4\.exe' >/dev/null; then seen=1; elif [ "$seen" = 1 ]; then echo "$NAME: THE GAME DIED after $i s; log ends: $(tail -1 "$L" | cut -c1-120)"; break; fi
    sleep 1
done
for i in $(seq 1 60); do pgrep -f '^Z:.*Fallout4\.exe' >/dev/null || break; sleep 1; done
pkill -f '^Z:.*Fallout4\.exe' 2>/dev/null && echo "killed a leftover game"
for n in left right present; do [ -f "$D/$n.bmp" ] && magick "$D/$n.bmp" -resize 800x "$OUT/$n.png"; done
for f in "$D"/*.pgm; do [ -f "$f" ] && magick "$f" "$OUT/$(basename "$f" .pgm).png" && rm -f "$f"; done   # full size: tools/borrowdiff.py scores by it
for f in "$D"/leftworld-rt*.bmp; do [ -f "$f" ] && magick "$f" -resize 640x "$OUT/$(basename "$f" .bmp).png"; done
[ -n "${KEEPWORLD:-}" ] && for f in "$D"/leftworld-rt*.bmp "$D"/rightworld-rt*.bmp; do [ -f "$f" ] && mv "$f" "$OUT/"; done   # KEEPWORLD=1: [Debug] bDumpDepth's world targets at full size too
for f in "$D"/eye*.bmp "$D"/ao-eye*.bmp "$D"/eye*-depth.raw "$D"/eye*-aodepth.raw "$D"/eye*-motion.raw "$D"/eye*-camera.txt; do [ -f "$f" ] && mv "$f" "$OUT/"; done   # [Debug] bDumpDepth, for tools/warpeye.py
for f in "$D"/game-reticle-*.bmp; do [ -f "$f" ] && magick "$f" "$OUT/$(basename "$f" .bmp).png"; done   # [Debug] bDumpGameReticles, full size
for f in "$D"/rt*.bmp "$D"/after*.bmp; do [ -f "$f" ] && magick "$f" -resize 640x "$OUT/$(basename "$f" .bmp).png"; done
[ -f "shots/$NAME-window-small.png" ] && mv "shots/$NAME-window-small.png" "$OUT/window.png" && rm -f "shots/$NAME-window.png"
cp "$L" "$OUT/NGVR.log" 2>/dev/null
grep -E 'dump at world render' "$L" | cut -c30-200
grep -E 'timing' "$L" | tail -1 | cut -c30-220
grep -E '\[W\]|\[E\]' "$L" | cut -c30-200 | sort | uniq -c | sort -rn | head -5
echo "$NAME: $(ls "$OUT" | tr '\n' ' ')"
