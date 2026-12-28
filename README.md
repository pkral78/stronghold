# Stronghold (1993) — C++26 Engine Reimplementation

[![CI](https://github.com/pkral78/stronghold/actions/workflows/ci.yml/badge.svg)](https://github.com/pkral78/stronghold/actions/workflows/ci.yml)
[![Latest Release](https://img.shields.io/github/v/release/pkral78/stronghold?display_name=tag&label=Release)](https://github.com/pkral78/stronghold/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![C++26](https://img.shields.io/badge/Standard-C%2B%2B26-00599C.svg)
![Platforms](https://img.shields.io/badge/Targets-macOS%20%7C%20Windows%20%7C%20Linux%20%7C%20DOS32-444.svg)

Open-source Modern C++26 (`-std=c++26`) reimplementation and expansion of Stormfront Studios / SSI's 1993 kingdom simulator *Stronghold* — running natively on **macOS, Windows, and Linux** as well as in **32-bit protected-mode MS-DOS** with VESA VBE 2.0 true-color graphics, full 1993 parity mode (`-classic` / `F9`), and upgraded AD&D / BECMI tactical combat.

![1993 Classic 8-bit VGA vs Enhanced 32-bit True-Color 3D](https://cdn.jsdelivr.net/gh/pkral78/stronghold@main/assets/screenshots/hero-classic-vs-enhanced.png)

> [!IMPORTANT]
> **Bring Your Own Assets (BYOA) — Original Game Data Not Included**
>
> This repository and its releases contain **only engine source code, tools, tests, and newly created supplementary artwork**. Copyrighted original game files (`STRONG.EXE`, `STRONG.DAT`, `STRONG.SAV/`) are excluded via `.gitignore` and are never distributed here.
>
> To play, supply `STRONG.DAT` from your own legally purchased copy of *Stronghold (1993)* (available DRM-free on **GOG** and **Steam**).
>
> *Disclaimer: Unofficial fan reimplementation — not affiliated with or endorsed by Wizards of the Coast LLC, Hasbro, Inc., Strategic Simulations, Inc. (SSI), or Stormfront Studios. Dungeons & Dragons and Stronghold are trademarks of their respective owners.*

---

## Download & Play (Prebuilt Native Releases)

No DOSBox or DOSEMU required. Ready-to-run builds are published automatically via GitHub Actions on [**GitHub Releases**](https://github.com/pkral78/stronghold/releases/latest):

| Platform | Architecture | Package | Launch |
| --- | --- | --- | --- |
| **macOS** | Apple Silicon (`arm64`) | [`stronghold-*-macos-arm64.zip`](https://github.com/pkral78/stronghold/releases/latest) | Open `Stronghold.app` *(self-contained)* |
| **Windows** | 64-bit (`amd64`) | [`stronghold-*-windows-amd64.zip`](https://github.com/pkral78/stronghold/releases/latest) | Run `stronghold.exe` *(bundles `SDL2.dll`)* |
| **Linux** | 64-bit (`x86_64`) | [`stronghold-*-linux-x86_64.tar.gz`](https://github.com/pkral78/stronghold/releases/latest) | Run `./play.sh` *(requires `libsdl2-2.0-0`)* |
| **Linux** | ARM64 (`aarch64`) | [`stronghold-*-linux-arm64.tar.gz`](https://github.com/pkral78/stronghold/releases/latest) | Run `./play.sh` *(requires `libsdl2-2.0-0`)* |

### Setup (1 minute)

1. Download and extract the release archive for your platform.
2. Launch the app:
   - If *Stronghold (1993)* is installed in a standard **GOG** or **Steam** folder, **`STRONG.DAT`** is detected automatically (saves are kept next to the app without modifying your GOG/Steam directory).
   - Otherwise, copy **`STRONG.DAT`** directly into the extracted folder alongside `Stronghold.app` / `stronghold.exe` / `stronghold`. If `STRONG.DAT` is missing, the app starts with a dialog showing the exact folder path to drop it into.

---

## Engine & Gameplay Upgrades

### 1. Full Modern C++26 4-Tier Architecture
- Rewritten from the 1993 16-bit segmented x86 binary into strict **C++26 (`-std=c++26`)** compiled cleanly with `-Wall -Wextra -Werror` across Clang++, GCC 14+, and DJGPP.
- **Four compile-time enforced tiers** (`Core` → `Render` → `UI` → `Platform/App`) composed under a single non-copyable `GameApp` root with zero mutable game globals and deterministic RAII teardown.
- **100.0000% Classic Parity (`-classic` or live `F9` toggle):** Matches the original 1993 MS-DOS `STRONG.EXE` pixel-for-pixel, palette-for-palette, and byte-for-byte on 51,574-byte `SAVE.000`–`SAVE.999` save files (bidirectional save compatibility with 1993 saves).

### 2. VESA VBE 2.0 True-Color 3D Extension (`0x010F`)
- Extends the 1993 `320×200` 8-bit Mode `13h` renderer with a **32-bit true-color `320×200×32` linear framebuffer** (`VBE 2.0 Mode 0x010F` on DOS32, native 32-bit texture on SDL2), with automatic fallback to classic Mode `13h` on cards without VBE 2.0.
- **Triangulated + Z-buffered 3D terrain (`SotaTerrain3D`)** across all three seasonal palettes (Spring, Autumn, Winter) with procedural elevation shading, rippled reflective water, shoreline foam, and horizon fog.
- **Enhanced unit & battle rendering:** Directional sunlight and rim lighting, cast ground and altitude shadows, armor-tier visual highlights, RGBA32 mouse cursors, and organic shadow-casting hit-only battle VFX (`BattleVfxPool`) replacing uniform circular hit flashes.

![Seasonal 3D True-Color Terrain: Spring, Autumn, Winter](https://cdn.jsdelivr.net/gh/pkral78/stronghold@main/assets/screenshots/seasons-3d.png)

<details>
<summary>2D Overhead Map with Live True-Color 3D Mini-Preview</summary>

![2D Overhead Map and True-Color 3D Mini-Preview](https://cdn.jsdelivr.net/gh/pkral78/stronghold@main/assets/screenshots/map-2d-preview.png)

</details>

### 3. Native Cross-Platform Desktop Backend (SDL2 + OPL3)
- Dedicated `src/plat/sdl2/` backend for **macOS, Windows, and Linux** using pure C++26 `<filesystem>` and SDL2 — no emulator overhead.
- **Authentic audio synthesis:** 44.1 kHz stereo mixer combining linear-resampled panned 8-bit `.VOC` digital SFX with real-time **Nuked OPL3** FM synthesis via `libADLMIDI` (Bank 0 = Miles AIL/32 GM timbre bank) playing original `.XMI` music directly from `STRONG.DAT`.
- Crisp 4:3 CRT aspect scaling, HiDPI support, instant `Alt+Enter`/`Cmd+Enter` fullscreen toggle, and low-CPU idle pacing.

### 4. 32-bit Protected-Mode MS-DOS Build (`STRONG.EXE`)
- Compiles to a standalone **32-bit DPMI protected-mode DOS executable** (`build/dos32/STRONG.EXE`) using DJGPP (`i586-pc-msdosdjgpp-g++ -std=c++26`) bound with `CWSDSTUB`, eliminating the 1993 executable's 585 KB conventional RAM ceiling.
- Native **Miles AIL/32** Sound Blaster 16 digital PCM + OPL3 FM XMIDI audio driver integration.
- Built-in DOS crash/fatal-error logger (`CRASH.LOG`) with emergency AIL/32 IRQ teardown and automatic `STRONG.DBG` (`addr2line`) stack trace symbolization.

### 5. AD&D / BECMI Combat Upgrade & Original Bug Fixes
- **Authentic BECMI / AD&D combat mechanics** (disabled automatically in `-classic` mode):
  - Class/HD THAC0 tables, effective AC with armor bonuses, flanking bonuses, natural-20 critical hits, veteran multi-strike scaling, morale checks, and saving throws.
  - **55 autonomous unit abilities** spanning all 42 hero and monster unit types with unlock tiers, pacing staggers, and Tier-2 visual combat cues (Miss, Armor Block, Critical Hit, Morale Break).
  - Tiered enemy squad caps, seasonal monster growth balance, and aligned on-screen vs. off-screen/power-bar combat resolution verified by a Monte Carlo fairness suite (`tests/test_battle_balance.cpp`).
- **Original 1993 engine & rule fixes:**
  - Fixed `SIGSEGV` when orphaned units (`region_idx == 0xFF` after stronghold destruction) attacked, gained XP, cast spells, or rolled saving throws.
  - Removed the 1993 printed-manual copy-protection word check on New Game.
  - Fixed legacy save loading edge cases, winter terrain black-triangle artifacts, palette/bitmap fade glitches, and tile-movement latency.

### 6. Missing & Extended Artwork (AI-Generated)
- **13 Missing Creature Portraits (`assets/portraits/PORT*.TGA`):** Thirteen monsters in the 1993 release had no portrait when inspected with the eye cursor. High-resolution illustrations were generated to match the 1993 painterly dark-fantasy tone and downscaled to crisp `115×104` 32-bit RGBA `.TGA` portraits rendered directly inside the classic inspection card.

![13 Missing Creature Portraits](https://cdn.jsdelivr.net/gh/pkral78/stronghold@main/assets/screenshots/creature-portraits.jpg)

- **55 Ability Animation Strips (`assets/anims/ANM01.TGA`–`ANM55.TGA`):** Custom 4-frame 32-bit RGBA pixel-art animation strips covering every hero class and monster archetype, matched to the proportions and visual weight of the original sprites.

![Sample of 55 Newly Generated 4-Frame Pixel-Art Ability Strips](https://cdn.jsdelivr.net/gh/pkral78/stronghold@main/assets/screenshots/ability-animations.png)

---

## Controls & Command-Line Options

| Key / Flag | Action |
| --- | --- |
| `F9` / `-classic` | Toggle between **32-bit True-Color + AD&D** and **1993 Classic 8-bit** mode |
| `Alt+Enter` / `Cmd+Enter` | Toggle Fullscreen / Windowed mode (native build) |
| `Ctrl+S` / `Ctrl+M` | Toggle Sound Effects / OPL3 Music |
| `--data-dir <folder>` | Load `STRONG.DAT` from a specific directory |
| `--fullscreen` / `--windowed` | Start in fullscreen or windowed mode |
| `--no-audio` | Start with audio disabled |

---

## Building from Source

### Native Desktop Build (macOS / Linux / Windows)

Requires CMake 3.20+, Ninja, a C++26 compiler (AppleClang 16+, Clang 18+, or GCC 14+), and SDL2 (`brew install cmake ninja sdl2` on macOS, `sudo apt install cmake ninja-build gcc-14 g++-14 libsdl2-dev pkg-config` on Ubuntu/Debian):

```bash
make native                                        # Configures CMake + libADLMIDI & builds build/native/stronghold
ctest --test-dir build/native --output-on-failure  # Runs native SDL2 backend tests
./build/native/stronghold                          # Runs directly (auto-detects original/ or GOG/Steam STRONG.DAT)
```

To package a distributable archive locally:

```bash
./tools/package_release.sh macos-arm64 build/native dist dev   # or windows-amd64 / linux-x86_64 / linux-arm64
```

### 32-bit Protected-Mode MS-DOS Build & Verification

Requires Clang++ (C++26), Python 3, and [DOSBox-X](https://dosbox-x.com/) for running/verifying the DOS32 target:

```bash
# 1. Place your legal copy of STRONG.DAT (and optionally STRONG.SAV/) in original/
# 2. One-time DJGPP + CWSDSTUB + JWasm + AIL/32 toolchain setup (gitignored under toolchain/):
./tools/setup_djgpp.sh

# 3. Build & verify:
make host                      # Host C++26 ASan+UBSan binary + libstronghold_core.a
make dos32                     # 32-bit DOS build/dos32/STRONG.EXE + STRONG.DBG (DOS32_NULL_AUDIO=1 for silent build)
make test                      # 11 Host ASan+UBSan unit & Monte Carlo battle balance suites
make verify32                  # DOSBox-X 32-bit golden pixel/palette/save parity verification
make play32                    # Launch build/dos32/STRONG.EXE in DOSBox-X (persistent saves in ~/.local/share/stronghold/play32)
```

---

## Architecture Overview

```text
GameApp (Tier 4 composition root — include/game_app.hpp, src/main.cpp)
 ├── Platform&         plat        // IVideo, IInput, IFileSystem, IAudio (SDL2 / DOS32 / Host)
 ├── AssetStore        assets      // RAII STRONG.DAT archive, directory, fonts, sprites, anim caches
 ├── HudState          hud         // Framebuffers, projection LUTs, wall columns, filters
 ├── AudioEngine       audio       // .VOC PCM + .XMI OPL3 playback & isolated audio_rng_
 ├── ClassicViewQuery  view_query  // Read-only IViewQuery bridge
 ├── ClassicGameEvents events      // One-way IGameEvents observer
 ├── GameEngine        engine      // Tier 1 (libstronghold_core.a): WorldState, BattleSim, AD&D rules, AI
 ├── MouseCursor       cursor      // 17x17 save-under + RGBA32 cursor compositing & hit testing
 ├── GameRenderer      renderer    // Tier 2 (read-only): SotaTerrain3D, BattleVfxPool, UnitFxCompositor, Terrain3D/Map2D/Hud
 └── UiController      ui          // Tier 3 (interactive, zero GameApp access): event loop + 17 UI controllers
```

| Tier | Include Boundary | Target |
| --- | --- | --- |
| **Tier 1 (Core)** | `-Iinclude/core -Isrc/plat/fs` | `libstronghold_core.a` — pure headless simulation; cannot include video, audio, input, render, or UI headers |
| **Tier 2 (Render)** | `-Iinclude/core -Iinclude/render -Isrc/plat -Isrc/plat/fs` | Read-only 3D/2D/VFX/HUD renderer; cannot include UI or `game_app.hpp` |
| **Tier 3 (UI & Plat)** | `-Iinclude/core -Iinclude/render -Iinclude/ui -Isrc/plat -Isrc/plat/fs` | Interactive UI controllers & SDL2/DOS32/Host backends; cannot include `game_app.hpp` |
| **Tier 4 (App)** | `-Iinclude` + Tier 3 | Composition roots (`src/main.cpp`, `src/plat/sdl2/native_main.cpp`, `src/plat/host/host_driver.cpp`) |

---

## License

Source code, build scripts, tools, and newly created supplementary artwork are released under the [MIT License](LICENSE). Third-party runtime libraries (`SDL2`, `libADLMIDI`) retain their respective open-source licenses (included as `THIRD_PARTY_LICENSES.txt` in binary releases).
