#!/usr/bin/env bash
# ghidra_analyze.sh - import the flat Fallout4.exe into a Ghidra project at re/ghidra and run full auto-analysis, saving when it finishes.
# Nothing is saved until then, so a reboot or an out-of-heap starts it over. re/ghidra is derived from Bethesda's executable: never publish it.
# It runs at low priority, so game test runs come first. To free the CPU for a while, pause and resume the JVM:
#   pkill -STOP -f '^/usr/lib/jvm/java.*AnalyzeHeadless'
#   pkill -CONT -f '^/usr/lib/jvm/java.*AnalyzeHeadless'
# The ^ anchor matters: unanchored, -f also matches any shell whose command line has the pattern.
set -euo pipefail

ROOT="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
GHIDRA="$HOME/.local/opt/ghidra_12.2_PUBLIC"
EXE="${NGVR_GAME:-/run/media/callum/gam/steamapps/common/Fallout 4}/Fallout4.exe"
OUT="$ROOT/re/ghidra"

[ ! -e "$OUT/FO4.gpr" ] || { echo "$OUT/FO4.gpr already exists; move it aside to re-analyse" >&2; exit 1; }
mkdir -p "$OUT"

# The FO4VR analysis in ../fo4-vr-plus ran out of heap at 20G and 28G, each after about 27 minutes, and got through on 40G. Above 32G Java stops
# compressing pointers, which would cost most of the extra heap; 16-byte object alignment keeps them compressed up to 64G. Ghidra's default of
# 2 GC threads is slow for a heap this big.
export GHIDRA_HEADLESS_MAXMEM="${NGVR_GHIDRA_HEAP:-52G}"
export GHIDRA_HEADLESS_JAVA_OPTIONS="-XX:ObjectAlignmentInBytes=16 -XX:ParallelGCThreads=6 ${GHIDRA_HEADLESS_JAVA_OPTIONS:-}"
exec nice -n 15 ionice -c3 "$GHIDRA/support/analyzeHeadless" "$OUT" FO4 \
    -import "$EXE" \
    -max-cpu 8 \
    -log "$OUT/application.log" \
    > "$OUT/analysis.log" 2>&1
