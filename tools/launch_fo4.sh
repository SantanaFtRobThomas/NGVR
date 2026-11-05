#!/usr/bin/env bash
# launch_fo4.sh - Fallout 4 (gam drive) through F4SE under Proton Experimental, on the RTX 5060 Ti. Modelled on
# ../fo4-vr-plus/launch_fo4vr.sh. It doesn't start SteamVR or ALVR: have the headset streaming first. With no runtime
# the plugin runs flat, and [Debug] bFakeHeadset=1 in the installed INI opens no SteamVR session at all.
#
# Usage: launch_fo4.sh [--debug] [--no-f4se] [game args...]
set -euo pipefail
GAME_DIR="/run/media/callum/gam/steamapps/common/Fallout 4"
COMPAT_DATA="/run/media/callum/gam/steamapps/compatdata/377160"
STEAM_DIR="$HOME/.local/share/Steam"
PROTON="$STEAM_DIR/steamapps/common/Proton - Experimental/proton"
LOG_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)/logs"

DEBUG=0 USE_F4SE=1
while [ $# -gt 0 ]; do
    case "$1" in
        --debug)   DEBUG=1 ;;
        --no-f4se) USE_F4SE=0 ;;
        *) break ;;
    esac
    shift
done
[ -f "$GAME_DIR/Fallout4.exe" ] || { echo "[ERROR] Game not found at: $GAME_DIR" >&2; exit 1; }
mkdir -p "$LOG_DIR" "$COMPAT_DATA"

unset __EGL_VENDOR_LIBRARY_FILENAMES VK_DRIVER_FILES VK_ICD_FILENAMES WAYLAND_DISPLAY
export __GLX_VENDOR_LIBRARY_NAME=nvidia __NV_PRIME_RENDER_OFFLOAD=1 __VK_LAYER_NV_optimus=NVIDIA_only
export LIBVA_DRIVER_NAME=nvidia VDPAU_DRIVER=nvidia
export DXVK_FILTER_DEVICE_NAME="RTX 5060"
export DISPLAY="${DISPLAY:-:0}"

export SteamAppId=377160 SteamGameId=377160
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$STEAM_DIR"
export STEAM_COMPAT_DATA_PATH="$COMPAT_DATA"
export STEAM_COMPAT_SHADER_PATH="/run/media/callum/gam/steamapps/shadercache/377160"
export DXVK_LOG_PATH="$LOG_DIR"
mkdir -p "$STEAM_COMPAT_SHADER_PATH"

# DLSS under Proton needs NVAPI, which Proton hides unless asked. It changes what the game's own NVIDIA libraries see, so it's off until DLSS needs it:
# on when [DLSS] bEnable=1 in the installed INI, or with NGVR_NVAPI=1. Anyone launching from Steam puts PROTON_ENABLE_NVAPI=1 DXVK_ENABLE_NVAPI=1 in the launch options.
if [ "${NGVR_NVAPI:-0}" = 1 ] || sed -n '/^\[DLSS\]/,/^\[[A-Z]/p' "$GAME_DIR/Data/F4SE/Plugins/NGVR.ini" 2>/dev/null | grep -q '^bEnable=1'; then
    export PROTON_ENABLE_NVAPI=1 DXVK_ENABLE_NVAPI=1
fi

if [ "$DEBUG" = 1 ]; then
    export PROTON_LOG=1 PROTON_LOG_DIR="$LOG_DIR" DXVK_LOG_LEVEL=info
fi

EXE="f4se_loader.exe"; [ "$USE_F4SE" = 1 ] || EXE="Fallout4.exe"
cd "$GAME_DIR"
echo "[INFO] Starting $EXE (Proton Experimental, RTX 5060 Ti, debug=$DEBUG)"
exec "$PROTON" run "$GAME_DIR/$EXE" "$@"
