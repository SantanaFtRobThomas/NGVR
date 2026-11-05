#!/usr/bin/env bash
# ghidra_decompile.sh ADDRESS... - print the decompiled C of the functions containing these addresses, from
# the analysed project in re/ghidra. Read-only: it doesn't change the project.
set -euo pipefail
ROOT=$(dirname "$(dirname "$(readlink -f "$0")")")
export GHIDRA_HEADLESS_MAXMEM=12G
"$HOME/.local/opt/ghidra_12.2_PUBLIC/support/analyzeHeadless" "$ROOT/re/ghidra" FO4 \
    -process Fallout4.exe -noanalysis -readOnly \
    -scriptPath "$ROOT/tools/ghidra_scripts" -postScript Fo4Decompile.java "$@" 2>&1 \
  | sed -n '/Fo4Decompile.java>/,/INFO  ANALYZING changes/p' | sed -E 's/^INFO  Fo4Decompile.java> //; /^INFO  ANALYZING changes/d; s/ \(GhidraScript\) *$//'
