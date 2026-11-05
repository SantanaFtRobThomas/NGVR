#!/usr/bin/env bash
# get_streamline.sh [--dev] [--uninstall] - put NVIDIA's Streamline and DLSS DLLs where NGVR's [DLSS] section looks for them.
#   They're NVIDIA's, under NVIDIA's licence (bin/x64/nvngx_dlss.license.txt in the SDK), and aren't part of this repository or
#   NGVR's release. NGVR loads them at run time if they're there and runs without them if they aren't.
#   --dev takes the SDK's unsigned development build, for its logging and overlay. Never ship that.
set -euo pipefail
GAME="${NGVR_GAME:-/run/media/callum/gam/steamapps/common/Fallout 4}"
DEST="$GAME/Data/F4SE/Plugins/NGVR_Streamline"
URL=https://github.com/NVIDIA-RTX/Streamline/releases/download/v2.14.16/streamline-sdk-v2.14.16.zip
SHA=32041e51db0cab709a271b72a352281b690c2abbd669a827809401a5dd23956b
CACHE="${NGVR_CACHE:-$HOME/.cache/ngvr}"
SUB=bin/x64
for a in "$@"; do case "$a" in
    --dev) SUB=bin/x64/development ;;
    --uninstall) rm -rf "${DEST:?}"; echo "removed $DEST"; exit 0 ;;
    *) echo "unknown argument $a" >&2; exit 2 ;;
esac; done
mkdir -p "$CACHE" "$DEST"
ZIP="$CACHE/streamline-sdk-v2.14.16.zip"
[ -f "$ZIP" ] || curl -fL --retry 3 -H 'User-Agent: ngvr-build' -o "$ZIP" "$URL"
echo "$SHA  $ZIP" | sha256sum -c -
rm -f "${DEST:?}"/*.dll
for f in sl.interposer.dll sl.common.dll sl.dlss.dll nvngx_dlss.dll nvngx_dlss.license.txt; do unzip -o -q -j "$ZIP" "$SUB/$f" -d "$DEST"; done
ls -la "$DEST"
