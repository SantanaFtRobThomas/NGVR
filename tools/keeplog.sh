#!/usr/bin/env bash
# keeplog.sh - run by the launchers (quickload.sh, testrun.sh) before they delete NGVR.log for a new run. A log from a session in the
# real headset (its config says "[Debug] bFakeHeadset = 0") is copied to logs/play/ as NGVR-DATE-TIME.log, the time its first line
# has, with the crash logs and dumps Addictol's crash logger wrote since then and its own log. Harness logs (bFakeHeadset = 1) are left
# alone: each run copies its own to its dump folder. Nothing is copied twice.
# The launchers delete the log because they wait for lines in the new one; that's also why [Debug] iLogHistory's rotation, done by
# NGVR as the log opens, only ever happens for a game started from Steam. 2026-11-16: a harness run started as the user's game closed
# deleted the user's play-test log this way.
set -uo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
DIR="/run/media/callum/gam/steamapps/compatdata/377160/pfx/drive_c/users/steamuser/Documents/My Games/Fallout4/F4SE"
L="$DIR/NGVR.log"
[ -s "$L" ] || exit 0
grep -aq 'config: \[Debug\] bFakeHeadset = 0' "$L" || exit 0
first=$(head -c 14 "$L" | tr -d '[')            # hh:mm:ss.mmm of the first line
day=$(date -r "$L" +%F)                         # the day it was last written; a session past midnight gets the later day
start="$day ${first%.*}"
# A log last written just after midnight that began before it: its start was the day before.
[ "$(date -d "$start" +%s 2>/dev/null || echo 0)" -gt "$(date -r "$L" +%s)" ] && start="$(date -d "$day -1 day" +%F) ${first%.*}"
stamp=$(date -d "$start" +%Y%m%d-%H%M%S 2>/dev/null) || { echo "keeplog: can't read the log's start time ($first)" >&2; exit 0; }
OUT=logs/play
mkdir -p "$OUT"
[ -e "$OUT/NGVR-$stamp.log" ] && exit 0
cp -p "$L" "$OUT/NGVR-$stamp.log"
mkdir -p "$OUT/NGVR-$stamp-crash"
find "$DIR" -maxdepth 1 \( -name 'crash-*.log' -o -name 'crash-*.dmp' \) -newermt "$start" -exec cp -p {} "$OUT/NGVR-$stamp-crash/" \;
cp -p "$DIR/AddictolCrashLogger.log" "$OUT/NGVR-$stamp-crash/" 2>/dev/null
rmdir "$OUT/NGVR-$stamp-crash" 2>/dev/null
echo "keeplog: the play session's log kept as $OUT/NGVR-$stamp.log"
