#!/usr/bin/env python3
"""f10shot.py - press F10 while playing in the headset, and what the headset shows and the game's window both get saved.

The headset's picture comes over adb: both eyes after lens warp, at 3664x1920. It's black if the headset is off the head. It's taken raw
and encoded here, because asking the Quest for a PNG (adb screencap -p, as tools/questshot.sh does) keeps it busy for 6 s, and the frame
rate fell while it did. The window is the game's flat picture, at the window's size. The two are taken together, so they show the same moment.

Shots go to shots/f10/ as shot-DATE-TIME-quest.png and shot-DATE-TIME-window.png. The shutter sound means F10 was heard, and plays straight
away. An error sound afterwards means nothing saved. Each press logs the time and which window had the focus.

Keys are read from /dev/input, so the game keeps the focus. That needs the input group. Every key on the keyboard reaches this
process, but only F10 presses are acted on and nothing else is kept.

It stops after 10 minutes with no game running, so it can wait through a restart, or on Ctrl+C.

usage: f10shot.py          watch for F10
       f10shot.py --once   one shot now, then exit
"""
import os
import re
import select
import shutil
import struct
import subprocess
import sys
import threading
import time

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "shots", "f10")
WINDOW_CLASS = "steam_app_377160"
IDLE_LIMIT = 600.0
GAME_CHECK_SECONDS = 5.0
# One press can arrive twice, from a remapper's virtual keyboard and the real one.
REPEAT_SECONDS = 0.5
SOUNDS = "/usr/share/sounds/freedesktop/stereo/"
SHUTTER = "camera-shutter.oga"
ERROR = "dialog-error.oga"
EV_KEY, KEY_F10 = 1, 68
# struct input_event on 64-bit Linux: timeval (two longs), type, code, value.
EVENT = struct.Struct("qqHHi")


def play(name):
    player = shutil.which("pw-play") or shutil.which("paplay")
    if player and os.path.exists(SOUNDS + name):
        subprocess.Popen([player, SOUNDS + name], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def x_env():
    """The desktop's X display, with the XAUTHORITY of the session that owns it."""
    env = dict(os.environ, DISPLAY=":0")
    pids = subprocess.run(["pgrep", "-x", "plasmashell"], capture_output=True, text=True).stdout.split()
    if pids:
        with open(f"/proc/{pids[0]}/environ", "rb") as f:
            for item in f.read().split(b"\0"):
                if item.startswith(b"XAUTHORITY="):
                    env["XAUTHORITY"] = item.split(b"=", 1)[1].decode()
    return env


def game_window(env):
    clients = subprocess.run(["xprop", "-root", "_NET_CLIENT_LIST"], env=env, capture_output=True, text=True).stdout
    for window in re.findall(r"0x[0-9a-fA-F]+", clients):
        names = subprocess.run(["xprop", "-id", window, "WM_CLASS"], env=env, capture_output=True, text=True).stdout
        if WINDOW_CLASS in names:
            return window
    return None


def new_stem():
    stem = os.path.join(OUT, time.strftime("shot-%Y%m%d-%H%M%S"))
    path = stem
    number = 2
    while os.path.exists(path + "-quest.png") or os.path.exists(path + "-window.png"):
        path = f"{stem}-{number}"
        number += 1
    return path


def active_window(env):
    """The class of the window with the focus, or what's known of it: a Wayland window isn't on this list."""
    active = subprocess.run(["xprop", "-root", "_NET_ACTIVE_WINDOW"], env=env, capture_output=True, text=True).stdout
    found = re.search(r"0x[0-9a-fA-F]+", active)
    if not found or int(found.group(0), 16) == 0:
        return "no X window (a Wayland window, or none)"
    names = subprocess.run(["xprop", "-id", found.group(0), "WM_CLASS"], env=env, capture_output=True, text=True).stdout
    return names.split("=", 1)[-1].strip() or found.group(0)


def save_quest(raw, path):
    """adb's raw capture: width, height, format and colour space as four little-endian ints, then RGBA. Encoded at low priority, so the game isn't held up."""
    width, height = struct.unpack_from("<II", raw)
    pixels = raw[16:]
    if len(pixels) != width * height * 4:
        print(f"no headset shot: {len(raw)} bytes isn't a {width}x{height} picture", flush=True)
        return
    result = subprocess.run(["nice", "-n", "19", "magick", "-size", f"{width}x{height}", "-depth", "8", "rgba:-", "-alpha", "off",
                             "-define", "png:compression-level=1", path], input=pixels, capture_output=True)
    if result.returncode:
        print(f"no headset shot: {result.stderr.decode(errors='replace').strip()}", flush=True)
    else:
        print(path, flush=True)


def shot():
    """Save one shot of each. Returns how many of them were taken, after saying why for any that weren't."""
    play(SHUTTER)
    pressed = time.time()
    env = x_env()
    os.makedirs(OUT, exist_ok=True)
    stem = new_stem()
    print(f"F10 at {time.strftime('%H:%M:%S', time.localtime(pressed))}; the focus is on {active_window(env)}", flush=True)
    quest = subprocess.Popen(["adb", "exec-out", "screencap"], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    taken = 0
    window = game_window(env)
    if window:
        path = stem + "-window.png"
        try:
            result = subprocess.run(["import", "-silent", "-window", window, path], env=env, capture_output=True, text=True, timeout=15)
            if result.returncode or not os.path.exists(path):
                print(f"no window shot: {result.stderr.strip()}", flush=True)
            else:
                print(path, flush=True)
                taken += 1
        except subprocess.TimeoutExpired:
            print("no window shot: the grab took over 15 s", flush=True)
    else:
        print("no window shot: the game's window wasn't found", flush=True)
    try:
        raw, errors = quest.communicate(timeout=15)
    except subprocess.TimeoutExpired:
        quest.kill()
        raw, errors = quest.communicate()
        errors = b"it took over 15 s"
    if quest.returncode or len(raw) < 16:
        print(f"no headset shot: {errors.decode(errors='replace').strip()}", flush=True)
    else:
        threading.Thread(target=save_quest, args=(raw, stem + "-quest.png")).start()
        taken += 1
    if not taken:
        play(ERROR)
    return taken


def keyboards():
    """Every device with a kbd handler whose KEY bitmap has F10: bit 4 of the second 64-bit word from the right."""
    devices = []
    with open("/proc/bus/input/devices") as f:
        for block in f.read().split("\n\n"):
            lines = block.splitlines()
            handlers = [line for line in lines if line.startswith("H: Handlers=")]
            keys = [line for line in lines if line.startswith("B: KEY=")]
            if not handlers or not keys or "kbd" not in handlers[0]:
                continue
            words = keys[0].split("=", 1)[1].split()[::-1]
            if len(words) > 1 and int(words[1], 16) >> 4 & 1:
                devices += ["/dev/input/" + name for name in handlers[0].split("=")[1].split() if name.startswith("event")]
    return devices


def game_running():
    return subprocess.run(["pgrep", "-x", "Fallout4.exe"], stdout=subprocess.DEVNULL).returncode == 0


def f10_pressed(data):
    for start in range(0, len(data) - EVENT.size + 1, EVENT.size):
        _, _, kind, code, value = EVENT.unpack_from(data, start)
        if kind == EV_KEY and code == KEY_F10 and value == 1:
            return True
    return False


def watch():
    files = []
    for path in keyboards():
        try:
            files.append(os.open(path, os.O_RDONLY | os.O_NONBLOCK))
        except OSError as e:
            print(f"{path}: {e}", flush=True)
    if not files:
        print("no keyboard readable in /dev/input, so F10 can't work", flush=True)
        return 1
    print(f"ready: F10 saves a shot into {OUT} (keys from {len(files)} device(s))", flush=True)
    last_game = last_check = time.monotonic()
    last_shot = 0.0
    while files:
        ready, _, _ = select.select(files, [], [], GAME_CHECK_SECONDS)
        now = time.monotonic()
        if now - last_check >= GAME_CHECK_SECONDS:
            last_check = now
            if game_running():
                last_game = now
            elif now - last_game > IDLE_LIMIT:
                print("no game for 10 minutes, so stopping", flush=True)
                return 0
        pressed = False
        for fd in ready:
            try:
                pressed = f10_pressed(os.read(fd, EVENT.size * 64)) or pressed
            except BlockingIOError:
                continue
            except OSError:
                # An unplugged keyboard.
                files.remove(fd)
                os.close(fd)
        # Timed from the end of the last shot, so a press made while one was being taken doesn't queue another.
        if pressed and time.monotonic() - last_shot >= REPEAT_SECONDS:
            shot()
            last_shot = time.monotonic()
    print("every keyboard has gone, so stopping", flush=True)
    return 1


def main():
    if sys.argv[1:] == ["--once"]:
        return 0 if shot() else 1
    if sys.argv[1:]:
        print(__doc__)
        return 2
    try:
        return watch()
    except KeyboardInterrupt:
        return 0


if __name__ == "__main__":
    sys.exit(main())
