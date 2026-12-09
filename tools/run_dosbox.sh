#!/usr/bin/env bash
# Launch the rebuilt build/STRONG.EXE interactively in DOSBox-X using a staged
# copy of original/STRONG.DAT and original/STRONG.SAV so original/ is never
# modified in place.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STAGE="${STRONG_RUN_DIR:-/tmp/strong_play}"

if [[ ! -f "$ROOT/build/STRONG.EXE" ]]; then
    echo "build/STRONG.EXE not found; run 'make link' first." >&2
    exit 1
fi
if [[ ! -f "$ROOT/original/STRONG.DAT" ]]; then
    echo "original/STRONG.DAT not found." >&2
    exit 1
fi

mkdir -p "$STAGE/STRONG.SAV"
cp "$ROOT/build/STRONG.EXE" "$STAGE/STRONG.EXE"
if [[ ! -f "$STAGE/STRONG.DAT" ]]; then
    cp "$ROOT/original/STRONG.DAT" "$STAGE/STRONG.DAT"
fi
if [[ -d "$ROOT/original/STRONG.SAV" ]] && [[ ! -f "$STAGE/STRONG.SAV/GAME.CFG" ]]; then
    cp "$ROOT/original/STRONG.SAV/"* "$STAGE/STRONG.SAV/"
fi

CONF="$STAGE/strong.conf"
cat > "$CONF" << EOF
[dosbox]
machine=svga_s3
memsize=16

[cpu]
core=normal
cputype=386
cycles=60000

[dos]
xms=true
ems=true
umb=true

[sblaster]
sbtype=sb16

[autoexec]
mount c "$STAGE"
c:
STRONG.EXE
exit
EOF

exec dosbox-x -fastlaunch -conf "$CONF" "$@"
