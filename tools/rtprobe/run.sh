#!/bin/bash
# tools/rtprobe/run.sh OUTDIR [WINE] [INSTANCES...]: builds rtprobe.exe and rq.cso into OUTDIR, copies the DLLs beside them and runs
# it once per instance count, output in OUTDIR/out-N.txt. No window opens. Not while the game runs: it times the GPU.
#   WINE: a wine binary (default: the system's). Never a game's Proton prefix: on 2026-12-15 the build step's system Wine, given
#   WINEPREFIX, updated Fallout 4's Proton prefix (shots/work/s1112/pfx-incident-1215). So WINEPREFIX under compatdata is refused.
#   D3D11/DXGI come from beside Fallout4.exe (NGVR's DXVK if installed), D3D12 from the game prefix (Proton's vkd3d-proton).
#   This shell's VK_DRIVER_FILES may name the AMD card only, so the NVIDIA driver is named here.
set -e
OUT=${1:?OUTDIR}; WINE=${2:-wine}; shift $(( $# < 2 ? $# : 2 ))
[ $# -eq 0 ] && set -- 2048 8192
pgrep -x Fallout4.exe > /dev/null && { echo "the game is running"; exit 3; }
case "${WINEPREFIX:-}" in *compatdata*) echo "WINEPREFIX is a Proton game prefix: refused"; exit 3;; esac
HERE=$(cd "$(dirname "$0")" && pwd)
GAME="/run/media/callum/gam/steamapps/common/Fallout 4"
SYS32="/run/media/callum/gam/steamapps/compatdata/377160/pfx/drive_c/windows/system32"
mkdir -p "$OUT"
cp "$GAME/d3d11.dll" "$GAME/dxgi.dll" "$SYS32/d3d12.dll" "$SYS32/d3d12core.dll" "$OUT/"
dxc -T cs_6_5 -E main -O3 -Fo "$OUT/rq.cso" "$HERE/rq.hlsl"
cp "$HERE/rtprobe.cpp" "$OUT/"
(cd "$OUT" && env -u WINEPREFIX -u WINESERVER WINEDEBUG=-all ~/.local/opt/msvc/bin/x64/cl /nologo /std:c++20 /O2 /EHsc /W3 rtprobe.cpp /link /SUBSYSTEM:CONSOLE > build.txt)
NV=/usr/share/vulkan/icd.d/nvidia_icd.x86_64.json:/usr/share/vulkan/icd.d/nvidia_icd.i686.json
for n in "$@"; do
  (cd "$OUT" && VK_DRIVER_FILES=$NV VK_ICD_FILENAMES=$NV WINEDEBUG=-all WINEDLLOVERRIDES="d3d11,dxgi,d3d12,d3d12core=n,b" \
    DXVK_FILTER_DEVICE_NAME="RTX 5060" VKD3D_FILTER_DEVICE_NAME="RTX 5060" DXVK_CONFIG="dxvk.enableOpenVR = False; dxvk.enableOpenXR = False" \
    VKD3D_DEBUG=none timeout 300 "$WINE" rtprobe.exe rq.cso "$n" > "out-$n.txt" 2> "err-$n.txt") || echo "instances $n: exit $?"
  echo "== $n instances"; cat "$OUT/out-$n.txt"
done
