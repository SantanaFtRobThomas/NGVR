#!/bin/bash
# build.sh [DIR] - builds DXVK with NGVR's shading-rate patch (ngvr-vrs.patch) for [Stereo] bFoveatedShading, and ngvr-perf.patch
# (a prefetch in the allocation cache: the render thread 0.3 ms a frame less in Diamond City, batch-1183). DIR defaults to
# ~/dxvk-ngvr; the clone goes in DIR/src, the build in DIR/build.w64. Needs MinGW (x86_64-w64-mingw32-g++), meson, ninja and glslang.
#
# To use it, copy DIR/build.w64/src/d3d11/d3d11.dll and DIR/build.w64/src/dxgi/dxgi.dll beside Fallout4.exe (Proton loads them before
# its own), and turn pipeline libraries off, either in a dxvk.conf there:
#     dxvk.enableGraphicsPipelineLibrary = False
# or in Steam's launch options: DXVK_CONFIG="dxvk.enableGraphicsPipelineLibrary = False" %command%
# Delete the two DLLs to go back to Proton's own. The patch is against the commit below, Proton Experimental's DXVK of 2026-11-06.
#
# Any DXVK under Proton, this build or Proton's own (both run): the line
#     d3d11.cachedDynamicResources = c
# in the same dxvk.conf (or ;-separated in DXVK_CONFIG) puts the game's dynamic constant buffers, about 12,000 small uploads a frame,
# in cached system memory instead of write-combined video memory. On an RTX 5060 Ti without a resizable BAR at Diamond City, at
# UltraPerformance: the frame 13.15, 13.07, 13.15 ms without it against 12.02, 12.12, 12.18 with it, no late wait; 10.33, 10.84,
# 10.38 against 9.63, 9.57, 9.65 with [VR] bLatePoseWait and bWaitAtGBuffer (HANDOFF, batches 1258 and 1261). The GPU then reads the
# constants over PCIe, about 0.3 ms more of its time, so where the GPU holds the frame it's a little slower: DLAA 13.01, 13.13
# against 13.11, 13.16 ms; Quality at its whole size 15.67, 15.66 against 15.82, 15.86. Performance: 14.14, 14.13 against 13.44,
# 13.52 (batch-1262).
set -e
COMMIT=a78a467cadb22bee928904290cf8e7921b121851
DIR="${1:-$HOME/dxvk-ngvr}"
PATCH="$(cd "$(dirname "$0")" && pwd)/ngvr-vrs.patch"
PERF="$(cd "$(dirname "$0")" && pwd)/ngvr-perf.patch"   # the render thread's own costs (after the shading-rate patch)
mkdir -p "$DIR"
cd "$DIR"
if [ ! -d src ]; then
    git clone https://github.com/doitsujin/dxvk.git src
fi
cd src
git checkout -q "$COMMIT"
git submodule update --init --recursive
git apply --check "$PATCH" 2>/dev/null && git apply "$PATCH" || git apply --reverse --check "$PATCH" || { echo "the patch doesn't apply to $(git describe --always)"; exit 1; }
git apply --check "$PERF" 2>/dev/null && git apply "$PERF" || git apply --reverse --check "$PERF" || { echo "the perf patch doesn't apply"; exit 1; }
cd ..
[ -d build.w64 ] || meson setup --cross-file src/build-win64.txt --buildtype release build.w64 src
ninja -C build.w64
ls -l build.w64/src/d3d11/d3d11.dll build.w64/src/dxgi/dxgi.dll
