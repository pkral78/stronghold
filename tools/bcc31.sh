#!/usr/bin/env bash
# Headless wrapper to run Borland C++ 3.1 tools (BCC.EXE, TLINK.EXE, TASM.EXE, etc.)
# inside DOSBox-X without opening a GUI window.
#
# Usage:
#   tools/bcc31.sh 'BCC -ml -2 -Y -c -ID:\INCLUDE -nC:\BUILD C:\BUILD\TEST.C'
#
# Mounts:
#   C: -> project root
#   D: -> toolchain/bc31

set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CMD="${1:-BCC}"
mkdir -p "$ROOT/build"
LOG="$ROOT/build/DOS_OUT.LOG"
ERR="$ROOT/build/DOS_ERR.TXT"
BAT="$ROOT/build/_RUN.BAT"
CONF="$ROOT/build/_BCC31.CONF"
rm -f "$LOG" "$ERR"

printf '@echo off\r\nSET PATH=D:\\BIN;C:\\\r\n%s > C:\\BUILD\\DOS_OUT.LOG\r\nIF NOT ERRORLEVEL 1 GOTO DONE\r\necho EXIT_ERR > C:\\BUILD\\DOS_ERR.TXT\r\n:DONE\r\n' "$CMD" > "$BAT"

cat > "$CONF" <<EOF
[sdl]
autolock=false

[dosbox]
machine=svga_s3
memsize=16

[cpu]
core=normal
cputype=386
cycles=max

[mixer]
nosound=true

[autoexec]
@echo off
mount c "$ROOT"
mount d "$ROOT/toolchain/bc31"
c:
call C:\BUILD\_RUN.BAT
exit
EOF

SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy dosbox-x -silent -nogui -conf "$CONF" >/dev/null 2>&1 || true

if [ -f "$LOG" ]; then
    tr -d '\r' < "$LOG"
fi
if [ -f "$ERR" ]; then
    exit 1
fi
