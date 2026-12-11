#!/usr/bin/env bash
# Set up the 32-bit flat DOS DJGPP cross-compiler (i586-pc-msdosdjgpp-gcc)
# and volkertb/ail32-djgpp into untracked toolchain/ directories.
#
# Usage:
#   ./tools/setup_djgpp.sh                  # download + build + install
#   ./tools/setup_djgpp.sh --download-only  # clone repos & download archives only
#   ./tools/setup_djgpp.sh --no-download    # build & install from cached downloads
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TOOLCHAIN_DIR="$ROOT/toolchain"
BUILD_GCC_DIR="$TOOLCHAIN_DIR/build-gcc"
DJGPP_PREFIX="$TOOLCHAIN_DIR/djgpp"
AIL32_DIR="$TOOLCHAIN_DIR/ail32"
AIL32_DRIVERS_DIR="$AIL32_DIR/drivers"
AIL2_ZIP="$TOOLCHAIN_DIR/AIL2.ZIP"
JWASM_SRC_DIR="$TOOLCHAIN_DIR/jwasm-src"
JWASM_BIN="$TOOLCHAIN_DIR/jwasm/jwasm"
CWSDPMI_DIR="$DJGPP_PREFIX/share/cwsdpmi"

AIL2_SHA256="bf26a2eeeb57580fc1c72e3f368dda86f98071a2b3be2c8c4c917d0b67acfc10"
CWSDPMI_SHA256="deacda0488e1cdd7c4a9f32fab45662b34c0ed6b2d7d4d13bc07041b62004a8c"
TMP_AIL2=""

cleanup() {
    if [[ -n "$TMP_AIL2" ]]; then
        rm -rf "$TMP_AIL2"
    fi
}
trap cleanup EXIT

verify_sha256() {
    local file="$1"
    local expected="$2"
    local actual=""

    if command -v sha256sum >/dev/null 2>&1; then
        actual="$(sha256sum "$file" | awk '{print $1}')"
    elif command -v shasum >/dev/null 2>&1; then
        actual="$(shasum -a 256 "$file" | awk '{print $1}')"
    else
        echo "ERROR: Neither sha256sum nor shasum found to verify $file" >&2
        return 1
    fi
    if [[ "$actual" != "$expected" ]]; then
        echo "ERROR: SHA-256 mismatch for $file" >&2
        echo "  expected: $expected" >&2
        echo "  actual:   $actual" >&2
        return 1
    fi
}

MODE="full"
for arg in "$@"; do
    case "$arg" in
        --download-only) MODE="download" ;;
        --no-download)   MODE="build" ;;
        -h|--help)
            sed -n '2,9p' "$0"
            exit 0
            ;;
        *)
            echo "Unknown option: $arg" >&2
            exit 1
            ;;
    esac
done

# Ensure toolchain/ stays gitignored
if ! git -C "$ROOT" check-ignore -q toolchain/; then
    echo "ERROR: toolchain/ is not gitignored in $ROOT/.gitignore" >&2
    exit 1
fi

# Prefer Homebrew modern bash (5.x), texinfo (makeinfo), gnu-sed, and coreutils on macOS
if [[ "$(uname -s)" == "Darwin" ]]; then
    for extra_bin in \
        /opt/homebrew/bin \
        /opt/homebrew/opt/texinfo/bin \
        /opt/homebrew/opt/gnu-sed/libexec/gnubin \
        /opt/homebrew/opt/coreutils/libexec/gnubin \
        /usr/local/opt/texinfo/bin \
        /usr/local/opt/gnu-sed/libexec/gnubin; do
        if [[ -d "$extra_bin" ]]; then
            PATH="$extra_bin:$PATH"
        fi
    done
    export PATH
fi

if [[ "$MODE" != "download" ]]; then
    for req in makeinfo dos2unix nasm; do
        if ! command -v "$req" >/dev/null 2>&1; then
            echo "ERROR: Missing required host tool '$req' (on macOS: brew install texinfo dos2unix nasm)" >&2
            exit 1
        fi
    done
fi

mkdir -p "$TOOLCHAIN_DIR"

# 1. Clone jwt27/build-gcc and volkertb/ail32-djgpp (unless --no-download)
if [[ "$MODE" != "build" ]]; then
    if [[ ! -d "$BUILD_GCC_DIR/.git" ]]; then
        echo "Cloning https://github.com/jwt27/build-gcc into $BUILD_GCC_DIR ..."
        git clone https://github.com/jwt27/build-gcc "$BUILD_GCC_DIR"
    else
        echo "jwt27/build-gcc already cloned at $BUILD_GCC_DIR"
    fi

    if [[ ! -d "$AIL32_DIR/.git" ]]; then
        echo "Cloning https://github.com/volkertb/ail32-djgpp into $AIL32_DIR ..."
        git clone https://github.com/volkertb/ail32-djgpp "$AIL32_DIR"
    else
        echo "volkertb/ail32-djgpp already cloned at $AIL32_DIR"
    fi

    if [[ ! -d "$JWASM_SRC_DIR/.git" ]]; then
        echo "Cloning https://github.com/Baron-von-Riedesel/JWasm into $JWASM_SRC_DIR ..."
        git clone --depth 1 https://github.com/Baron-von-Riedesel/JWasm.git "$JWASM_SRC_DIR"
    else
        echo "Baron-von-Riedesel/JWasm already cloned at $JWASM_SRC_DIR"
    fi

    if [[ ! -f "$AIL2_ZIP" ]]; then
        echo "Downloading Miles AIL/32 freeware SDK (AIL2.ZIP) ..."
        curl -fL "https://www.thegleam.com/ke5fx/misc/AIL2.ZIP" -o "$AIL2_ZIP.tmp" \
            || curl -fL "http://www.thegleam.com/ke5fx/misc/AIL2.ZIP" -o "$AIL2_ZIP.tmp"
        if ! verify_sha256 "$AIL2_ZIP.tmp" "$AIL2_SHA256"; then
            rm -f "$AIL2_ZIP.tmp"
            exit 1
        fi
        mv -f "$AIL2_ZIP.tmp" "$AIL2_ZIP"
    else
        echo "AIL2.ZIP already downloaded at $AIL2_ZIP"
        verify_sha256 "$AIL2_ZIP" "$AIL2_SHA256"
    fi
fi

if [[ ! -f "$BUILD_GCC_DIR/build-djgpp.sh" ]]; then
    echo "ERROR: $BUILD_GCC_DIR/build-djgpp.sh not found; run without --no-download first." >&2
    exit 1
fi

# Prefer GCC 16.2.0 if supported by build-gcc; otherwise select the newest supported gcc-* package
GCC_PKG=""
if [[ -f "$BUILD_GCC_DIR/common/gcc-16.2.0" ]]; then
    GCC_PKG="gcc-16.2.0"
else
    LATEST_VER="$(
        ls -1 "$BUILD_GCC_DIR/common/" 2>/dev/null \
            | sed -n 's/^gcc-\([0-9][0-9.]*\)$/\1/p' \
            | sort -V \
            | tail -n 1
    )"
    if [[ -n "$LATEST_VER" ]]; then
        GCC_PKG="gcc-${LATEST_VER}"
    else
        GCC_PKG="gcc"
    fi
fi
echo "Selected DJGPP GCC package: $GCC_PKG"

# Pick modern bash (>= 4.0) for jwt27/build-gcc scripts (${var^^} parameter expansion)
BASH_BIN=""
for candidate in "$(command -v bash || true)" /opt/homebrew/bin/bash /usr/local/bin/bash; do
    if [[ -n "$candidate" && -x "$candidate" ]]; then
        ver="$("$candidate" -c 'echo "${BASH_VERSINFO[0]:-0}"' 2>/dev/null || echo 0)"
        if [[ "$ver" =~ ^[0-9]+$ ]] && (( ver >= 4 )); then
            BASH_BIN="$candidate"
            break
        fi
    fi
done
if [[ -z "$BASH_BIN" ]]; then
    echo "ERROR: Bash >= 4.0 is required for jwt27/build-gcc (macOS /bin/bash 3.2 is unsupported; install with: brew install bash)" >&2
    exit 1
fi

BUILD_ARGS=(
    --batch
    --target=i586-pc-msdosdjgpp
    --prefix="$DJGPP_PREFIX"
    --enable-languages=c,c++
)
if [[ "$MODE" == "download" ]]; then
    BUILD_ARGS+=(--only-download)
elif [[ "$MODE" == "build" ]]; then
    BUILD_ARGS+=(--no-download)
fi
BUILD_ARGS+=(djgpp binutils "$GCC_PKG")

# 2. Download/build DJGPP toolchain
(
    cd "$BUILD_GCC_DIR"
    "$BASH_BIN" ./build-djgpp.sh "${BUILD_ARGS[@]}"
)

# 3. Download/extract CWSDPMI r7 (CWSDPMI.EXE + CWSDSTUB.EXE)
CWSDPMI_ZIP="$BUILD_GCC_DIR/download/csdpmi7b.zip"
if [[ "$MODE" != "build" ]] && [[ ! -f "$CWSDPMI_ZIP" ]]; then
    mkdir -p "$BUILD_GCC_DIR/download"
    echo "Downloading CWSDPMI r7 (csdpmi7b.zip) ..."
    curl -fL "https://www.delorie.com/pub/djgpp/current/v2misc/csdpmi7b.zip" -o "$CWSDPMI_ZIP.tmp" \
        || curl -fL "https://www.mirrorservice.org/sites/ftp.delorie.com/pub/djgpp/current/v2misc/csdpmi7b.zip" -o "$CWSDPMI_ZIP.tmp" \
        || curl -fL "http://www.mirrorservice.org/sites/ftp.delorie.com/pub/djgpp/current/v2misc/csdpmi7b.zip" -o "$CWSDPMI_ZIP.tmp"
    if ! verify_sha256 "$CWSDPMI_ZIP.tmp" "$CWSDPMI_SHA256"; then
        rm -f "$CWSDPMI_ZIP.tmp"
        exit 1
    fi
    mv -f "$CWSDPMI_ZIP.tmp" "$CWSDPMI_ZIP"
fi

if [[ "$MODE" != "download" ]]; then
    if [[ -f "$CWSDPMI_ZIP" ]]; then
        verify_sha256 "$CWSDPMI_ZIP" "$CWSDPMI_SHA256"
        mkdir -p "$CWSDPMI_DIR"
        unzip -uoq "$CWSDPMI_ZIP" -d "$CWSDPMI_DIR"
        for exe in CWSDPMI.EXE CWSDSTUB.EXE CWSDPR0.EXE; do
            if [[ -f "$CWSDPMI_DIR/bin/$exe" ]]; then
                cp -f "$CWSDPMI_DIR/bin/$exe" "$DJGPP_PREFIX/i586-pc-msdosdjgpp/bin/$exe"
            fi
        done
    fi

    # 4. Build JWasm (>= v2.21 with -djgpp support) for assembling ail32.asm
    if [[ ! -x "$JWASM_BIN" ]] && [[ -d "$JWASM_SRC_DIR" ]]; then
        echo "Building JWasm into $JWASM_BIN ..."
        mkdir -p "$(dirname "$JWASM_BIN")"
        if [[ "$(uname -s)" == "Darwin" ]]; then
            make -C "$JWASM_SRC_DIR" -f CLUnix.mak -j4 extra_c_flags="-D__FreeBSD__ -DNDEBUG -O2" || true
            clang "$JWASM_SRC_DIR/build/CLUnixR/"*.o -o "$JWASM_BIN"
        else
            make -C "$JWASM_SRC_DIR" -f GccUnix.mak -j4
            cp -f "$JWASM_SRC_DIR/build/GccUnixR/jwasm" "$JWASM_BIN"
        fi
    fi

    # 5. Extract Miles AIL/32 WR-variant driver DLLs + OPL/AD timbre banks
    if [[ -f "$AIL2_ZIP" ]]; then
        verify_sha256 "$AIL2_ZIP" "$AIL2_SHA256"
        TMP_AIL2="$(mktemp -d)"
        unzip -uoq "$AIL2_ZIP" REL105.ZIP -d "$TMP_AIL2"
        unzip -uoq "$TMP_AIL2/REL105.ZIP" "RELEASE.105/WR/*.DLL" "RELEASE.105/SAMPLE.OPL" "RELEASE.105/SAMPLE.AD" -d "$TMP_AIL2"
        mkdir -p "$AIL32_DRIVERS_DIR"
        cp -f "$TMP_AIL2/RELEASE.105/WR/"*.DLL "$AIL32_DRIVERS_DIR/"
        cp -f "$TMP_AIL2/RELEASE.105/SAMPLE.OPL" "$TMP_AIL2/RELEASE.105/SAMPLE.AD" "$AIL32_DRIVERS_DIR/"
        rm -rf "$TMP_AIL2"
        TMP_AIL2=""
    fi

    GCC_BIN="$DJGPP_PREFIX/bin/i586-pc-msdosdjgpp-gcc"
    if [[ ! -x "$GCC_BIN" ]]; then
        echo "ERROR: Expected compiler missing at $GCC_BIN" >&2
        exit 1
    fi
    echo ""
    echo "Installed DJGPP toolchain:"
    "$GCC_BIN" --version | head -n 2
    if [[ -x "$JWASM_BIN" ]]; then
        "$JWASM_BIN" -h | head -n 1
    fi
    echo "CWSDPMI staged at: $CWSDPMI_DIR/bin/"
    echo "AIL/32 cloned at:  $AIL32_DIR"
    echo "AIL/32 drivers at: $AIL32_DRIVERS_DIR"
fi
