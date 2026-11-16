#!/usr/bin/env bash
# quickload.sh [KEY=VALUE ...] ["console command" ...] - into the game at Sanctuary in clear weather, with a 10mm pistol in hand,
# a combat rifle and 200 rounds for each. A new game each time, so nothing touches your saves. Have SteamVR and ALVR streaming first.
#   KEY=VALUE changes a setting for this run (a key in several sections is written Section.KEY): tools/quickload.sh iUiWidth=0 fRenderScale=1
#   Anything else is a console command to run after the load: tools/quickload.sh "player.additem 8E736 1"
# The installed NGVR.ini goes back as it was as soon as the game has read it, and this script ends there: the game carries on by itself.
# The game plays its intro first, then starts the load about 2 s after the main menu comes up. Log: logs/quickload.out.
# It also starts the F10 watcher (tools/f10shot.py) if that isn't running, so F10 works in the headset.
# NGVR_NESTED=1 runs it in the private nested session, for tests.
set -uo pipefail
HERE="$(dirname "$(readlink -f "$0")")"   # before the cd: $0 may be relative to where it was started
cd "$HERE/.."
GAME="${NGVR_GAME:-/run/media/callum/gam/steamapps/common/Fallout 4}"
INI="$GAME/Data/F4SE/Plugins/NGVR.ini"
L="/run/media/callum/gam/steamapps/compatdata/377160/pfx/drive_c/users/steamuser/Documents/My Games/Fallout4/F4SE/NGVR.log"

pgrep -x Fallout4.exe >/dev/null && { echo "the game is already running" >&2; exit 1; }
pgrep -x steam >/dev/null || { echo "Steam isn't running: start it first, as 'steam -silent'" >&2; exit 1; }
[ -f "$INI" ] || { echo "no NGVR.ini at $INI: run ./build.sh --install" >&2; exit 1; }
pgrep -x vrserver >/dev/null || echo "note: SteamVR isn't running, so the headset may not come up"

KEEP=$(mktemp)
cp "$INI" "$KEEP"
restore() { [ -f "$KEEP" ] && cp "$KEEP" "$INI" && rm -f "$KEEP"; }
trap restore EXIT
python3 -I "$HERE/devini.py" merge "$INI" || exit 1   # developers' settings, so set_key can set them

set_key() {   # KEY or Section.KEY; a bare key found in more than one section stops the run, since it would change them all.
    case "$1" in
        *.*) sed -i "/^\[${1%.*}\]/,/^\[/ s|^${1##*.}=.*|${1##*.}=$2|" "$INI" ;;
        *) [ "$(grep -c "^$1=" "$INI")" -gt 1 ] && { echo "$1 is in more than one section: say Section.$1" >&2; exit 2; }
           sed -i "s|^$1=.*|$1=$2|" "$INI" ;;
    esac
}

# Form ids from Fallout4.esm. Each gun's ammo is the one its own record names. fw is the clear weather.
LOADED='fw 2B52A; player.additem 4822 1; player.additem 1F276 200; player.additem DF42E 1; player.additem 1F66A 200'
OVERRIDES=()
for arg in "$@"; do
    case "$arg" in
        *=*) OVERRIDES+=("$arg") ;;
        *) LOADED="$LOADED; $arg" ;;
    esac
done
set_key sStartupCommands 'coc SanctuaryExt'
set_key sLoadedCommands "$LOADED"
set_key sLaterCommands 'player.equipitem 4822'
for kv in ${OVERRIDES[@]+"${OVERRIDES[@]}"}; do set_key "${kv%%=*}" "${kv#*=}"; done

mkdir -p logs
./tools/keeplog.sh   # the last play session's log to logs/play/ before it goes
rm -f "$L"
if [ "${NGVR_NESTED:-0}" = 1 ]; then
    NGVR_NESTED_ENV="$PWD/logs/.nested-quickload.env" setsid ./tools/nested-run.sh "$PWD/tools/launch_fo4.sh" > logs/quickload.out 2>&1 < /dev/null &
else
    setsid ./tools/launch_fo4.sh > logs/quickload.out 2>&1 < /dev/null &
    # F10 in the headset saves what it shows. The watcher stops by itself after 10 minutes with no game.
    pgrep -f '[f]10shot.py' >/dev/null || setsid python3 -I -B -u tools/f10shot.py > logs/f10shot.out 2>&1 < /dev/null &
fi

# The settings are read once, at the plugin's load, and that's done by the time it reports on the UI's size.
for i in $(seq 1 120); do
    grep -q 'ui size:' "$L" 2>/dev/null && { echo "the game is starting: the intro, then the load"; exit 0; }
    sleep 1
done
echo "the plugin hadn't loaded after 2 minutes: see logs/quickload.out, and the NGVR.log beside the game's saves" >&2
exit 1
