#!/usr/bin/env bash
# nested-run.sh CMD [ARGS...] - run a command in a private nested KWin session, as ../fo4-vr-plus does.
# It gets its own X server, so no windows appear on the desktop and the user's keyboard and mouse aren't
# taken. Sound goes to a null sink. Returns when CMD exits.
#
# NGVR_NESTED_ENV: if set, the session's DISPLAY and XAUTHORITY are written to this file so that other
# commands (window shots) can reach it.
set -euo pipefail

SOCKET=ngvr-nested
# A session that's still closing holds the socket, and a second KWin on it would fail at once.
for _ in $(seq 1 30); do
    pgrep -f "kwin_wayland.*--socket $SOCKET" >/dev/null || break
    sleep 1
done
RUN_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}/$SOCKET.d"
mkdir -p "$RUN_DIR"
INNER="$RUN_DIR/inner.sh"
ARGS="$RUN_DIR/args"

printf '%s\0' "$@" > "$ARGS"
cat > "$INNER" <<INNEREOF
#!/bin/bash
if [ -n "${NGVR_NESTED_ENV:-}" ]; then
    { echo "DISPLAY=\$DISPLAY"; echo "XAUTHORITY=\$XAUTHORITY"; } > "${NGVR_NESTED_ENV:-}"
fi
export PULSE_SINK=ngvr_test
mapfile -d '' -t CMD < "$ARGS"
exec "\${CMD[@]}"
INNEREOF
chmod +x "$INNER"

SINK=$(pactl load-module module-null-sink sink_name=ngvr_test sink_properties=device.description=NGVR-test 2>/dev/null || true)
cleanup() { [ -n "$SINK" ] && pactl unload-module "$SINK" 2>/dev/null || true; }
trap cleanup EXIT

dbus-run-session -- kwin_wayland --virtual --xwayland --no-global-shortcuts --no-lockscreen \
    --no-kactivities --socket "$SOCKET" --width 1920 --height 1080 --exit-with-session="$INNER"
