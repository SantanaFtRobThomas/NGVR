#!/usr/bin/env bash
# build.sh - build NGVR.dll with msvc-wine (see cmake/msvc-wine-x64.cmake) and run the tests under Wine.
#   build.sh [--install] [--debug] [--clean]
#   --install  copy the plugin, its INI and openvr_api.dll into the game (unless the game is running)
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
GAME="${NGVR_GAME:-/run/media/callum/gam/steamapps/common/Fallout 4}"
CFG=Release; INSTALL=0; CLEAN=0
for a in "$@"; do case "$a" in --install) INSTALL=1;; --debug) CFG=Debug;; --clean) CLEAN=1;; *) echo "unknown arg $a" >&2; exit 2;; esac; done
B=build/$CFG
[ "$CLEAN" = 1 ] && rm -rf "$B"
export WINEDEBUG=-all
if [ ! -f "$B/build.ninja" ]; then
  cmake -G Ninja -S . -B "$B" -DCMAKE_TOOLCHAIN_FILE=cmake/msvc-wine-x64.cmake -DCMAKE_BUILD_TYPE=$CFG
fi
cmake --build "$B"
(cd "$B" && ctest -j8 --output-on-failure)  # side by side: one at a time, each starts Wine from cold (6 s a test)
if [ "$INSTALL" = 1 ]; then
  [ -d "$GAME/Data" ] || { echo "no game at '$GAME': set NGVR_GAME to the Fallout 4 folder" >&2; exit 1; }
  if pgrep -f '^Z:.*Fallout4\.exe' >/dev/null; then echo "game is running: not installing" >&2; exit 1; fi
  install -m644 "$B/NGVR.dll" "$GAME/Data/F4SE/Plugins/NGVR.dll"
  [ -f "$B/NGVR.pdb" ] && install -m644 "$B/NGVR.pdb" "$GAME/Data/F4SE/Plugins/NGVR.pdb"
  [ -f "$GAME/Data/F4SE/Plugins/NGVR.ini" ] || install -m644 NGVR.ini "$GAME/Data/F4SE/Plugins/NGVR.ini"
  install -m644 extern/openvr/bin/win64/openvr_api.dll "$GAME/openvr_api.dll"
  echo "installed to $GAME"
fi
