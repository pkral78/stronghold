#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
GHIDRA_HEADLESS="/opt/homebrew/opt/ghidra/libexec/support/analyzeHeadless"
PROJ_DIR="$ROOT/ghidra_proj"
FLAT_EXE="$ROOT/extracted/STRONG_FLAT.EXE"
FLAT_MAP="$ROOT/docs/flat_map.json"
CRT_SYMS="$ROOT/docs/crt_symbols.json"
DECOMP_DIR="$ROOT/extracted/decomp_all"

export JAVA_HOME="/opt/homebrew/opt/openjdk@25/libexec/openjdk.jdk/Contents/Home"
export PATH="$JAVA_HOME/bin:$PATH"
# Keep Ghidra's user config/cache self-contained inside ghidra_proj/.home
GHIDRA_HOME_DIR="$PROJ_DIR/.home"
mkdir -p "$GHIDRA_HOME_DIR/Library/ghidra/ghidra_12.2_PUBLIC"
export JAVA_TOOL_OPTIONS="-Duser.home=$GHIDRA_HOME_DIR"

if [ ! -f "$FLAT_EXE" ]; then
    python3 "$ROOT/tools/inspect_exe.py" "$ROOT/original/STRONG.EXE" --json "$ROOT/docs/segment_map.json" --extract "$ROOT/extracted/exe"
    python3 "$ROOT/tools/flatten_fbov.py" "$ROOT/original/STRONG.EXE" "$ROOT/docs/segment_map.json" "$FLAT_EXE" --map "$FLAT_MAP"
fi

if [ ! -f "$CRT_SYMS" ] && [ -d "$ROOT/toolchain/bc31/LIB" ]; then
    python3 "$ROOT/tools/match_borland_lib.py" "$ROOT/original/STRONG.EXE" "$ROOT/docs/segment_map.json" "$ROOT/toolchain/bc31/LIB" --out "$CRT_SYMS"
fi

rm -rf "$PROJ_DIR/stronghold.gpr" "$PROJ_DIR/stronghold.rep"
mkdir -p "$PROJ_DIR" "$DECOMP_DIR"

"$GHIDRA_HEADLESS" "$PROJ_DIR" stronghold \
    -import "$FLAT_EXE" \
    -loader MzLoader \
    -processor "x86:LE:16:Real Mode" \
    -cspec default \
    -scriptPath "$ROOT/tools/ghidra" \
    -preScript SetupStronghold.java "$FLAT_MAP" "$CRT_SYMS" \
    -postScript ExportDecomp.java "$FLAT_MAP" "$DECOMP_DIR" "all" \
    -overwrite
