#!/usr/bin/env bash
# Launch the 32-bit DOS build (build/dos32/STRONG.EXE) in DOSBox-X using a
# staged copy of original/STRONG.DAT and original/STRONG.SAV so original/ is
# never modified in place.
#
# Usage:
#   tools/run_dosbox32.sh [--headless] [--audio] [--reset-save] [--time-limit SEC] [-- <dosbox-x args...>]
#
# Environment overrides:
#   STRONG_RUN32_DIR  Staging directory (default: ${XDG_DATA_HOME:-~/.local/share}/stronghold/play32,
#                     or /tmp/strong_play32_headless when --headless is set)
#   STRONG_EXE        Path to 32-bit STRONG.EXE (default: build/dos32/STRONG.EXE)
#   STRONG_AIL32_DIR  Directory containing AIL/32 WR *.DLL and SAMPLE.OPL/AD files
#                     (default: toolchain/ail32/drivers)
#   STRONG_CYCLES     DOSBox-X CPU cycles setting (default: 100000)
#   DOSBOX_X          DOSBox-X binary name/path (default: dosbox-x)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
EXE_PATH="${STRONG_EXE:-$ROOT/build/dos32/STRONG.EXE}"
AIL32_DIR="${STRONG_AIL32_DIR:-$ROOT/toolchain/ail32/drivers}"
CYCLES="${STRONG_CYCLES:-100000}"
DOSBOX_BIN="${DOSBOX_X:-dosbox-x}"

HEADLESS=0
FORCE_AUDIO=0
RESET_SAVE=0
TIME_LIMIT=""
EXTRA_ARGS=()

while [[ $# -gt 0 ]]; do
    case "$1" in
        --headless)
            HEADLESS=1
            shift
            ;;
        --audio)
            FORCE_AUDIO=1
            shift
            ;;
        --reset-save)
            RESET_SAVE=1
            shift
            ;;
        --time-limit)
            if [[ $# -lt 2 ]]; then
                echo "error: --time-limit requires a value" >&2
                exit 1
            fi
            TIME_LIMIT="$2"
            shift 2
            ;;
        --)
            shift
            EXTRA_ARGS+=("$@")
            break
            ;;
        *)
            EXTRA_ARGS+=("$1")
            shift
            ;;
    esac
done

if [[ -n "${STRONG_RUN32_DIR:-}" ]]; then
    STAGE="$STRONG_RUN32_DIR"
elif [[ "$HEADLESS" -eq 1 ]]; then
    STAGE="/tmp/strong_play32_headless"
else
    STAGE="${XDG_DATA_HOME:-$HOME/.local/share}/stronghold/play32"
fi

if [[ ! -f "$EXE_PATH" ]]; then
    echo "ERROR: $EXE_PATH not found; run 'make dos32' first." >&2
    exit 1
fi
if [[ ! -f "$ROOT/original/STRONG.DAT" ]]; then
    echo "ERROR: $ROOT/original/STRONG.DAT not found." >&2
    exit 1
fi

mkdir -p "$STAGE/STRONG.SAV"
cp -f "$EXE_PATH" "$STAGE/STRONG.EXE"

# Stage CWSDPMI.EXE if available (harmless when CWSDSTUB is embedded, needed if unstubbed)
CWSDPMI_SRC="$ROOT/toolchain/djgpp/share/cwsdpmi/bin/CWSDPMI.EXE"
if [[ -f "$CWSDPMI_SRC" ]]; then
    cp -f "$CWSDPMI_SRC" "$STAGE/CWSDPMI.EXE"
fi

# Stage AIL/32 WR driver *.DLL and FM timbre library (SAMPLE.OPL / SAMPLE.AD) if present
if [[ -d "$AIL32_DIR" ]]; then
    shopt -s nullglob nocaseglob
    for drv in "$AIL32_DIR"/*.dll "$AIL32_DIR"/*.opl "$AIL32_DIR"/*.ad; do
        cp -f "$drv" "$STAGE/"
    done
    shopt -u nullglob nocaseglob
fi

# Copy STRONG.DAT into staging directory so original/ is never mutated
if [[ ! -f "$STAGE/STRONG.DAT" ]]; then
    cp "$ROOT/original/STRONG.DAT" "$STAGE/STRONG.DAT"
fi

# Stage custom true-color 32-bit creature portraits (strict DOS 8.3 PORTRAIT/PORTxx.TGA)
if [[ -d "$ROOT/assets/portraits" ]]; then
    mkdir -p "$STAGE/PORTRAIT"
    shopt -s nullglob nocaseglob
    for tga in "$ROOT/assets/portraits/"*.tga; do
        cp -f "$tga" "$STAGE/PORTRAIT/"
    done
    shopt -u nullglob nocaseglob
fi

# Stage Wave-1 32-bit RGBA ability animation strips (strict DOS 8.3 ANIM/ANMxx.TGA)
if [[ -d "$ROOT/assets/anims" ]]; then
    mkdir -p "$STAGE/ANIM"
    shopt -s nullglob nocaseglob
    for tga in "$ROOT/assets/anims/"*.tga; do
        cp -f "$tga" "$STAGE/ANIM/"
    done
    shopt -u nullglob nocaseglob
fi

# Stage STRONG.SAV copy
if [[ "$RESET_SAVE" -eq 1 ]]; then
    rm -rf "$STAGE/STRONG.SAV"
    mkdir -p "$STAGE/STRONG.SAV"
fi
# One-time migration from legacy /tmp/strong_play32/STRONG.SAV so existing saves carry over
LEGACY_SAV="/tmp/strong_play32/STRONG.SAV"
if [[ "$HEADLESS" -eq 0 ]] && [[ "$RESET_SAVE" -eq 0 ]] && [[ "$STAGE/STRONG.SAV" != "$LEGACY_SAV" ]] && \
   [[ ! -f "$STAGE/STRONG.SAV/GAME.CFG" ]] && [[ -d "$LEGACY_SAV" ]]; then
    shopt -s nullglob
    legacy_files=("$LEGACY_SAV"/*)
    shopt -u nullglob
    if [[ ${#legacy_files[@]} -gt 0 ]]; then
        cp -a "${legacy_files[@]}" "$STAGE/STRONG.SAV/"
    fi
fi
if [[ -d "$ROOT/original/STRONG.SAV" ]] && [[ ! -f "$STAGE/STRONG.SAV/GAME.CFG" ]]; then
    cp "$ROOT/original/STRONG.SAV/"* "$STAGE/STRONG.SAV/"
    # Enable Sound Blaster + OPL3 audio by default for interactive play
    printf '5\r\n5\r\n7\r\n1\r\n' > "$STAGE/STRONG.SAV/GAME.CFG"
fi

if [[ "$FORCE_AUDIO" -eq 1 ]]; then
    printf '5\r\n5\r\n7\r\n1\r\n' > "$STAGE/STRONG.SAV/GAME.CFG"
fi

LOG_PATH="$STAGE/dosbox32.log"
CRASH_LOG="$STAGE/CRASH.LOG"
CONF="$STAGE/strong32.conf"
rm -f "$CRASH_LOG"

SDL_EXTRA=""
RENDER_EXTRA=""
MIXER_EXTRA=""
if [[ "$HEADLESS" -eq 1 ]]; then
    SDL_EXTRA="output=surface
autolock=false"
    RENDER_EXTRA="frameskip=10"
    if [[ "$FORCE_AUDIO" -eq 1 ]]; then
        MIXER_EXTRA="nosound=false"
    else
        MIXER_EXTRA="nosound=true"
        printf '3\r\n3\r\n0\r\n1\r\n' > "$STAGE/STRONG.SAV/GAME.CFG"
    fi
fi

cat > "$CONF" << EOF
[sdl]
$SDL_EXTRA

[dosbox]
machine=svga_s3
memsize=32

[log]
logfile=$LOG_PATH
fileio=false
vga=false
misc=false

[render]
$RENDER_EXTRA

[cpu]
core=normal
cputype=pentium
cycles=$CYCLES

[dos]
xms=true
ems=true
umb=true

[mixer]
$MIXER_EXTRA

[sblaster]
sbtype=sb16
oplmode=opl3

[autoexec]
mount c "$STAGE"
c:
STRONG.EXE
exit
EOF

CMD=("$DOSBOX_BIN" -fastlaunch -conf "$CONF")
if [[ -n "$TIME_LIMIT" ]]; then
    CMD+=(-time-limit "$TIME_LIMIT")
fi
if [[ ${#EXTRA_ARGS[@]} -gt 0 ]]; then
    CMD+=("${EXTRA_ARGS[@]}")
fi

set +e
if [[ "$HEADLESS" -eq 1 ]]; then
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "${CMD[@]}"
    DOSBOX_RC=$?
else
    "${CMD[@]}"
    DOSBOX_RC=$?
fi
set -e

if [[ -s "$CRASH_LOG" ]]; then
    echo "" >&2
    echo "=== STRONG.EXE CRASH.LOG ($CRASH_LOG) ===" >&2
    cat "$CRASH_LOG" >&2
    DBG_FILE="$ROOT/build/dos32/STRONG.DBG"
    ADDR2LINE="$ROOT/toolchain/djgpp/bin/i586-pc-msdosdjgpp-addr2line"
    if [[ -f "$DBG_FILE" ]] && [[ -x "$ADDR2LINE" ]]; then
        ADDRS=()
        while IFS= read -r addr; do
            [[ -n "$addr" ]] && ADDRS+=("$addr")
        done < <(grep -oE 'EIP=0x[0-9A-Fa-f]+|frame\[[0-9]+\]: 0x[0-9A-Fa-f]+' "$CRASH_LOG" | grep -oE '0x[0-9A-Fa-f]+')
        if [[ ${#ADDRS[@]} -gt 0 ]]; then
            echo "=== Symbolized backtrace ($DBG_FILE) ===" >&2
            "$ADDR2LINE" -e "$DBG_FILE" -f -C -p "${ADDRS[@]}" >&2 || true
        fi
    fi
fi

exit "$DOSBOX_RC"
