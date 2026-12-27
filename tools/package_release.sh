#!/usr/bin/env bash
# Package native Stronghold desktop releases for macOS (arm64), Windows (amd64),
# and Linux (x86_64 / arm64). Produces ready-to-run BYOA archives where users
# simply drop their legal STRONG.DAT into the extracted folder and launch.
#
# Usage:
#   tools/package_release.sh <platform> <build_dir> <out_dir> [version]
#
# Platforms:
#   macos-arm64
#   windows-amd64
#   linux-x86_64
#   linux-arm64
set -euo pipefail

if [[ $# -lt 3 || $# -gt 4 ]]; then
    echo "Usage: $0 <macos-arm64|windows-amd64|linux-x86_64|linux-arm64> <build_dir> <out_dir> [version]" >&2
    exit 1
fi

PLATFORM="$1"
BUILD_DIR="$2"
OUT_DIR="$3"
VERSION="${4:-dev}"

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
BUILD_DIR="$(cd "$BUILD_DIR" && pwd)"

STAGE_BASE="$(mktemp -d "${TMPDIR:-/tmp}/stronghold_pkg.XXXXXX")"
trap 'rm -rf "$STAGE_BASE"' EXIT

PKG_NAME="stronghold-${VERSION}-${PLATFORM}"
PKG_DIR="${STAGE_BASE}/${PKG_NAME}"
mkdir -p "$PKG_DIR"

write_common_docs() {
    local dst="$1"
    local launch_hint="$2"

    cp -f "$ROOT/LICENSE" "$dst/LICENSE"

    cat > "$dst/THIRD_PARTY_LICENSES.txt" << 'EOF'
Third-Party Open-Source Components
==================================

1. Simple DirectMedia Layer (SDL2)
   License: zlib License
   Source:  https://github.com/libsdl-org/SDL

2. libADLMIDI (Nuked OPL3 emulator + XMIDI sequencer + embedded AIL/32 bank)
   License: LGPL-2.1+ / GPL-3.0 / MIT (modular components)
   Source:  https://github.com/Wohlstand/libADLMIDI

3. Original Game Assets (NOT INCLUDED)
   STRONG.DAT from Stronghold: Kingdom Simulator (1993) is NOT distributed
   with this package and remains the property of its copyright holders.
EOF

    cat > "$dst/README-PLAY.txt" << EOF
Stronghold (1993) — Native Desktop Edition (${VERSION} / ${PLATFORM})
====================================================================

Quick Start (Bring Your Own Assets)
-----------------------------------
1. Copy STRONG.DAT from your legally owned copy of Stronghold (1993)
   (GOG or Steam) into THIS folder.
   (If you already have Stronghold installed via GOG or Steam in a
    standard location, it will be detected automatically.)
2. ${launch_hint}
3. If STRONG.DAT is missing, Stronghold will display an error message
   showing the exact folder where you need to place STRONG.DAT.

Controls & Tips
---------------
- Alt+Enter (or Cmd+Enter on macOS): Toggle Fullscreen / Windowed mode
- F9: Toggle Enhanced 32-bit True-Color 3D / Classic 1993 8-bit mode
- Ctrl+S / Ctrl+M: Toggle Sound Effects / Music
- Command-line flags:
    --data-dir <folder>   Load STRONG.DAT from a custom folder
    -classic              Start in 1993 8-bit classic mode
    --fullscreen          Start in fullscreen mode
    --no-audio            Start with audio disabled

Save Files
----------
Saves are stored in "strong.sav" next to STRONG.DAT when writable, or
automatically in your OS user-data directory if installed read-only.
EOF
}

copy_runtime_assets() {
    local dst="$1"
    mkdir -p "$dst/PORTRAIT" "$dst/ANIM"
    shopt -s nullglob nocaseglob
    for f in "$ROOT/assets/portraits/"*.tga; do
        cp -f "$f" "$dst/PORTRAIT/"
    done
    for f in "$ROOT/assets/anims/"*.tga; do
        cp -f "$f" "$dst/ANIM/"
    done
    shopt -u nullglob nocaseglob
}

# Recursively bundle non-system macOS dylibs (including sdl2-compat -> libSDL3)
# into Contents/Frameworks and rewrite all install names to @executable_path/../Frameworks/.
bundle_macos_dylibs() {
    local target_bin="$1"
    local frameworks_dir="$2"
    mkdir -p "$frameworks_dir"

    local queue=("$target_bin")
    local idx=0

    while [[ $idx -lt ${#queue[@]} ]]; do
        local cur="${queue[$idx]}"
        idx=$((idx + 1))

        local deps=()
        while IFS= read -r dep; do
            [[ -n "$dep" ]] && deps+=("$dep")
        done < <(otool -L "$cur" | tail -n +2 | awk '{print $1}')

        for dep in "${deps[@]}"; do
            case "$dep" in
                /System/*|/usr/lib/*|@executable_path/*)
                    continue
                    ;;
            esac

            local dep_base
            dep_base="$(basename "$dep")"
            local resolved=""
            if [[ -f "$dep" ]]; then
                resolved="$dep"
            elif [[ "$dep" == @rpath/* ]]; then
                for search in /opt/homebrew/lib /usr/local/lib /opt/homebrew/opt/sdl2/lib /opt/homebrew/opt/sdl3/lib; do
                    if [[ -f "$search/$dep_base" ]]; then
                        resolved="$search/$dep_base"
                        break
                    fi
                done
            fi

            if [[ -z "$resolved" ]]; then
                echo "WARNING: Could not resolve dylib dependency '$dep' of '$cur'" >&2
                continue
            fi

            local dst_lib="$frameworks_dir/$dep_base"
            if [[ ! -f "$dst_lib" ]]; then
                cp -L "$resolved" "$dst_lib"
                chmod 755 "$dst_lib"
                install_name_tool -id "@executable_path/../Frameworks/$dep_base" "$dst_lib"
                queue+=("$dst_lib")
            fi
            install_name_tool -change "$dep" "@executable_path/../Frameworks/$dep_base" "$cur"
        done
    done
}

case "$PLATFORM" in
    macos-arm64)
        BIN="$BUILD_DIR/stronghold"
        if [[ ! -f "$BIN" ]]; then
            echo "ERROR: Missing $BIN" >&2
            exit 1
        fi

        APP_DIR="$PKG_DIR/Stronghold.app"
        mkdir -p "$APP_DIR/Contents/MacOS" "$APP_DIR/Contents/Frameworks" "$APP_DIR/Contents/Resources"
        cp -f "$BIN" "$APP_DIR/Contents/MacOS/stronghold"
        chmod 755 "$APP_DIR/Contents/MacOS/stronghold"
        copy_runtime_assets "$APP_DIR/Contents/Resources"

        cat > "$APP_DIR/Contents/Info.plist" << EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>Stronghold</string>
    <key>CFBundleDisplayName</key>
    <string>Stronghold (1993)</string>
    <key>CFBundleIdentifier</key>
    <string>com.pkral.stronghold</string>
    <key>CFBundleVersion</key>
    <string>${VERSION}</string>
    <key>CFBundleShortVersionString</key>
    <string>${VERSION}</string>
    <key>CFBundleExecutable</key>
    <string>stronghold</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>LSMinimumSystemVersion</key>
    <string>13.0</string>
    <key>NSHighResolutionCapable</key>
    <true/>
</dict>
</plist>
EOF

        bundle_macos_dylibs "$APP_DIR/Contents/MacOS/stronghold" "$APP_DIR/Contents/Frameworks"

        # Homebrew's sdl2 package uses sdl2-compat, which dlopen()s @loader_path/libSDL3.dylib at runtime.
        if [[ -f "$APP_DIR/Contents/Frameworks/libSDL2-2.0.0.dylib" ]] && \
           strings "$APP_DIR/Contents/Frameworks/libSDL2-2.0.0.dylib" | grep -q "libSDL3.dylib"; then
            for sdl3_cand in /opt/homebrew/lib/libSDL3.dylib /usr/local/lib/libSDL3.dylib; do
                if [[ -f "$sdl3_cand" ]]; then
                    cp -L "$sdl3_cand" "$APP_DIR/Contents/Frameworks/libSDL3.dylib"
                    chmod 755 "$APP_DIR/Contents/Frameworks/libSDL3.dylib"
                    install_name_tool -id "@executable_path/../Frameworks/libSDL3.dylib" \
                        "$APP_DIR/Contents/Frameworks/libSDL3.dylib"
                    bundle_macos_dylibs "$APP_DIR/Contents/Frameworks/libSDL3.dylib" "$APP_DIR/Contents/Frameworks"
                    break
                fi
            done
        fi

        codesign --force --deep --sign - "$APP_DIR"

        write_common_docs "$PKG_DIR" "Double-click Stronghold.app (or copy STRONG.DAT into ~/Library/Application Support/Stronghold/Stronghold/)."

        ARCHIVE="$OUT_DIR/${PKG_NAME}.zip"
        rm -f "$ARCHIVE"
        (cd "$STAGE_BASE" && zip -qry "$ARCHIVE" "$PKG_NAME")
        echo "Packaged: $ARCHIVE"
        ;;

    windows-amd64)
        BIN="$BUILD_DIR/stronghold.exe"
        if [[ ! -f "$BIN" ]]; then
            echo "ERROR: Missing $BIN" >&2
            exit 1
        fi

        cp -f "$BIN" "$PKG_DIR/stronghold.exe"
        copy_runtime_assets "$PKG_DIR"

        # Bundle SDL2.dll and any non-Windows MSYS2 DLLs required by stronghold.exe
        if command -v ldd >/dev/null 2>&1; then
            while IFS= read -r dll_path; do
                if [[ -n "$dll_path" && -f "$dll_path" ]]; then
                    case "$dll_path" in
                        /[cC]/[wW][iI][nN][dD][oO][wW][sS]/*|/c/WINDOWS/*)
                            continue
                            ;;
                        *)
                            cp -f "$dll_path" "$PKG_DIR/"
                            ;;
                    esac
                fi
            done < <(ldd "$BIN" | awk '/=> \//{print $3}')
        fi
        # MSYS2 sdl2-compat dynamically LoadLibrary()s SDL3.dll at runtime
        if [[ -f "$PKG_DIR/SDL2.dll" ]] && [[ -f /ucrt64/bin/SDL3.dll ]]; then
            if strings "$PKG_DIR/SDL2.dll" 2>/dev/null | grep -qi "SDL3.dll"; then
                cp -f /ucrt64/bin/SDL3.dll "$PKG_DIR/"
            fi
        fi

        write_common_docs "$PKG_DIR" "Double-click stronghold.exe to play."

        ARCHIVE="$OUT_DIR/${PKG_NAME}.zip"
        rm -f "$ARCHIVE"
        if command -v zip >/dev/null 2>&1; then
            (cd "$STAGE_BASE" && zip -qry "$ARCHIVE" "$PKG_NAME")
        else
            powershell.exe -NoProfile -Command "Compress-Archive -Path '${PKG_DIR}' -DestinationPath '${ARCHIVE}' -Force"
        fi
        echo "Packaged: $ARCHIVE"
        ;;

    linux-x86_64|linux-arm64)
        BIN="$BUILD_DIR/stronghold"
        if [[ ! -f "$BIN" ]]; then
            echo "ERROR: Missing $BIN" >&2
            exit 1
        fi

        cp -f "$BIN" "$PKG_DIR/stronghold"
        chmod 755 "$PKG_DIR/stronghold"
        copy_runtime_assets "$PKG_DIR"

        cat > "$PKG_DIR/play.sh" << 'EOF'
#!/usr/bin/env bash
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
if command -v ldd >/dev/null 2>&1 && ldd "$DIR/stronghold" 2>/dev/null | grep -q "not found"; then
    echo "Missing shared libraries required by stronghold:" >&2
    ldd "$DIR/stronghold" | grep "not found" >&2
    echo "Install SDL2 (e.g. 'sudo apt install libsdl2-2.0-0' or 'sudo dnf install SDL2') and retry." >&2
    exit 1
fi
exec "$DIR/stronghold" "$@"
EOF
        chmod 755 "$PKG_DIR/play.sh"

        write_common_docs "$PKG_DIR" "Run ./play.sh (or ./stronghold). Requires SDL2 (e.g. sudo apt install libsdl2-2.0-0)."

        ARCHIVE="$OUT_DIR/${PKG_NAME}.tar.gz"
        rm -f "$ARCHIVE"
        tar -C "$STAGE_BASE" -czf "$ARCHIVE" "$PKG_NAME"
        echo "Packaged: $ARCHIVE"
        ;;

    *)
        echo "ERROR: Unknown platform '$PLATFORM'" >&2
        exit 1
        ;;
esac
