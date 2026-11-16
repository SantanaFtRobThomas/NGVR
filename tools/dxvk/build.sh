#!/bin/bash
# build.sh [DIR] - builds DXVK with NGVR's shading-rate patch (ngvr-vrs.patch) for [Stereo] bFoveatedShading. DIR defaults to
# ~/dxvk-ngvr; the clone goes in DIR/src, the build in DIR/build.w64. Needs MinGW (x86_64-w64-mingw32-g++), meson, ninja and glslang.
#
# To use it, copy DIR/build.w64/src/d3d11/d3d11.dll and DIR/build.w64/src/dxgi/dxgi.dll beside Fallout4.exe (Proton loads them before
# its own), and turn pipeline libraries off, either in a dxvk.conf there:
#     dxvk.enableGraphicsPipelineLibrary = False
# or in Steam's launch options: DXVK_CONFIG="dxvk.enableGraphicsPipelineLibrary = False" %command%
# Delete the two DLLs to go back to Proton's own. The patch is against the commit below, Proton Experimental's DXVK of 2026-11-06.
set -e
COMMIT=a78a467cadb22bee928904290cf8e7921b121851
DIR="${1:-$HOME/dxvk-ngvr}"
PATCH="$(cd "$(dirname "$0")" && pwd)/ngvr-vrs.patch"
mkdir -p "$DIR"
cd "$DIR"
if [ ! -d src ]; then
    git clone https://github.com/doitsujin/dxvk.git src
fi
cd src
git checkout -q "$COMMIT"
git submodule update --init --recursive
git apply --check "$PATCH" 2>/dev/null && git apply "$PATCH" || git apply --reverse --check "$PATCH" || { echo "the patch doesn't apply to $(git describe --always)"; exit 1; }
cd ..
[ -d build.w64 ] || meson setup --cross-file src/build-win64.txt --buildtype release build.w64 src
ninja -C build.w64
ls -l build.w64/src/d3d11/d3d11.dll build.w64/src/dxgi/dxgi.dll
