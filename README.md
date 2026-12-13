# Stronghold (1993, SSI) — Modern C++26 Reconstruction

Reverse engineering and clean Modern C++26 (`-std=c++26`) 4-tier OOP reconstruction of *Dungeons & Dragons: Stronghold: Kingdom Simulator* (1993, Stormfront Studios / Strategic Simulations, Inc.), with the goal of:

1. **Phase 1 — Reconstruct clean, portable C++26 sources** matching the original 16-bit MS-DOS `STRONG.EXE` (Borland C++ 1991, VROOMM `FBOV` overlays) at **100.0000%** pixel, palette, and 51,574-byte `SAVE.000` parity.
2. **Phase 2 — Modern native desktop port & enhancements** (CMake + SDL2 / HD renderer & UI built cleanly on top of the headless `libstronghold_core.a` engine).

> **Note:** Original copyrighted game binaries and data (`STRONG.EXE`, `STRONG.DAT`, `STRONG.SAV/`) are excluded via `.gitignore` and must be provided from your own legal copy under `original/`.

## Directory Layout

- `original/` *(gitignored)* — Your legal copy of the original game files.
- `include/` — Top-level composition root (`game_app.hpp` ONLY) and strict layer headers:
  - `include/core/` — Headless engine contracts, domain data types, C++26 templates (`grid2d.hpp`, `binary_io.hpp`, `scope_guard.hpp`), encapsulated `WorldMap`, `GameEngine` + all 12 domain services, `WorldState`, `BattleScene`, `BattleFrameSnapshot`, `EngineConfig`, `IGameEvents`, `IViewQuery`, `Rng`, immutable data tables.
  - `include/render/` — Read-only rendering & asset classes (`GameRenderer`, `Terrain3DRenderer`, `Map2DRenderer`, `EntityRenderer`, `HudRenderer`, `SpriteBlitter`, `FontRenderer`, `PaletteFader`, `AssetPacker`), `AssetStore` + `ScopedAssetPtr<T>`, `HudState` (≤ 68 render-shared fields), `gfx.hpp` (`namespace stronghold::gfx`), `asset_types.hpp`.
  - `include/ui/` — Interactive controller & frontend headers (`UiController`, `ClassicGameEvents`, `ClassicViewQuery`, `AudioEngine`, `MouseCursor` + `ScopedCursorHide`, `Key`, and all 17 UI sub-controller headers).
- `src/` — Thin `main.cpp` composition root, 3 strict OOP layers (`src/core/`, `src/render/`, `src/ui/`), and platform backends (`src/plat/fs/`, `src/plat/dos/`, `src/plat/host/`).
- `tests/` — Host C++26 unit tests (`test_plat`, `test_gfx_rng`, `test_dat_load`, `test_cursor_sync`, standalone headless `test_core_sim`) and Python end-to-end verification suite.
- `tools/` — DJGPP/AIL32 toolchain setup, golden capture, and DOSBox-X 32-bit launcher/verification scripts.
- `docs/` — Binary format notes, architecture design specs, segment maps, and reverse-engineering findings.
- `dosbox/` — DOSBox-X reference/debugging configuration.

## 4-Tier OOP Architecture & C++26 Templates (`namespace stronghold`)

Stronghold is split into **four compile-time enforced tiers** composed under a single non-copyable root object (`GameApp`) with zero mutable game globals, zero stateful domain/render/UI free functions, and strict acyclic RAII destruction order. Normal exits, `GameExit` fatal unwinds, and `DriverExit` unwinds destruct every subsystem cleanly (`ui` → `renderer` → `cursor` → `engine` → `events` → `view_query` → `audio` → `hud` → `assets` → `Platform&`).

```
GameApp (Tier 4 composition root in include/game_app.hpp & src/main.cpp)
 ├── Platform&         plat        // IVideo, IInput, IFileSystem, IAudio
 ├── AssetStore        assets      // RAII STRONG.DAT archive, directory, fonts, sprites, anim caches
 ├── HudState          hud         // Render-shared framebuffers, projection LUTs, wall columns, filters (68 fields)
 ├── AudioEngine       audio       // PCM/XMIDI playback & isolated audio_rng_ (destroyed before AssetStore)
 ├── ClassicViewQuery  view_query  // Read-only IViewQuery bridge (HudState, IInput ticks, STRONG.DAT strides)
 ├── ClassicGameEvents events      // One-way semantic IGameEvents observer bound to UiController*
 ├── GameEngine        engine      // Tier 1 (libstronghold_core.a): isolated Rng, WorldState (WorldMap), BattleScene + 12 services
 ├── MouseCursor       cursor      // 17x17 save-under compositing, hit testing, polling, ScopedCursorHide
 ├── GameRenderer      renderer    // Tier 2 (read-only): isolated visual_rng_, SpriteBlitter, FontRenderer, PaletteFader, AssetPacker, Terrain3D/Map2D/Entity/Hud
 └── UiController      ui          // Tier 3 (interactive, zero GameApp access): main loop, key dispatch + 17 UI classes
```

### Complete OOP Class Map

- **Tier 1 — Headless Core Engine (`src/core/` → `libstronghold_core.a`)**
  - `WorldMap` (`include/core/world_map.hpp`, owned by `WorldState::map`) — encapsulates private `elev_` (`RowMajor`), `flags_` (`RowMajor`), and `objs_` (`ColMajor`) `HeapGrid2D`s behind `(x, y)` terrain/slope/water/flatness queries and `raw_*_span()` views for exact 51,574-byte `SAVE.000` I/O.
  - 12 domain services value-owned by `GameEngine`:
    1. `KingdomRules` (`kingdom_rules.hpp`) — dice/stat rolling, wisdom mod, popularity, tile/group rules, view-toggle check
    2. `SaveSerializer` (`save_serializer.hpp`) — exact 51,574-byte `SAVE.000`–`SAVE.999` binary serialization via `BinaryReader`/`BinaryWriter`
    3. `WorldGenerator` (`world_generator.hpp`) — procedural landmass, rivers, slopes, water masks, tile defs, session reset
    4. `Pathfinder` (`pathfinder.hpp`) — 161×161 BFS pathfinding and enemy wall-breaching
    5. `UnitManager` (`unit_manager.hpp`) — unit spawn, splitting, XP/leveling, AC, visibility, and battle-active queries
    6. `ConstructionSim` (`construction_sim.hpp`) — building placement, build queue, stronghold placement, map wrapping
    7. `EconomySim` (`economy_sim.hpp`) — income, food, housing, taxes, morale, border expansion, population growth
    8. `KingdomAI` (`kingdom_ai.hpp`) — strategic AI commander, raid dispatch, enemy lord spawning, war declarations
    9. `SpellSystem` (`spell_system.hpp`) — combat spellcasting, area/projectile effects, clerical/wizard spell rules
    10. `BattleSim` (`battle_sim.hpp`) — real-time courtyard battle AI, display entities, combat rules, offscreen skirmishes
    11. `OrderSystem` (`order_system.hpp`) — tile passability, per-tile orders, movement ticks, fog-of-war, batch unit commands
    12. `SeasonVictorySim` (`season_victory_sim.hpp`) — seasonal progression, promotion thresholds, campaign victory/defeat

- **Tier 2 — Read-Only Rendering & Asset Layer (`src/render/`)**
  - `namespace stronghold::gfx` (`gfx.hpp`) — pure stateless pixel primitives, geometry, RLE, and FLI chunk decoders
  - `GameRenderer` (`renderer.hpp`) value-owns acyclic helpers (isolated `visual_rng_`):
    - `SpriteBlitter` (`sprite_blitter.hpp`) — clipped/scaled/RLE sprite blitting and screen capture
    - `FontRenderer` (`font_renderer.hpp`) — bitmap font parsing (`static parse`), text measurement, line/clipped rendering
    - `PaletteFader` (`palette_fader.hpp`) — seasonal palette unpacking, fade steps, 5-layer cutscene parallax
    - `AssetPacker` (`asset_packer.hpp`) — LBM loading, core/building/UI sprite manifests, unit animation tables
    - `Terrain3DRenderer`, `Map2DRenderer`, `EntityRenderer`, `HudRenderer` — read-only `const WorldState&` / `const BattleScene&` / `const BattleFrameSnapshot&` renderers

- **Tier 3 — Interactive UI, Audio & Cursor (`src/ui/`)**
  - `UiController` (`ui_controller.hpp`), `ClassicGameEvents` (bound to `UiController*`), `ClassicViewQuery`, `AudioEngine` (isolated `audio_rng_`), `MouseCursor`
  - 17 UI sub-controllers value-owned by `UiController` (holding `UiController &ui_` only; zero `GameApp` references):
    - `ConfigManager`, `AppBootstrap`, `MessageWaiter`, `FliPlayer`, `CutscenePlayer`, `DialogSystem`, `HighScoresView`, `AdvisorHelp`, `InspectorPanel`, `UnitCardPanel`, `BuildMenu`, `KingdomScreen`, `MainMenu`, `CommandController`, `ViewInputController`, `HudInputController`, `TitleDemo`

### Targeted C++26 Templates

- `HeapGrid2D<T, W, H, GridLayout>` (`include/core/grid2d.hpp`) — compile-time `GridLayout::RowMajor` (`y * W + x`) vs `GridLayout::ColMajor` (`x * H + y`) dispatch via `if constexpr`, plus `requires std::unsigned_integral<T>` `and_rect`/`or_rect` bitmask ops.
- `FixedGrid2D<T, W, H>` (`include/core/grid2d.hpp`) — inline `std::array`-backed 2D grids for `BattleScene::ent_grid_air` & `ent_grid_gnd`.
- `BinaryReader` / `BinaryWriter` (`include/core/binary_io.hpp`) — concept-constrained (`requires std::is_trivially_copyable_v<T>`) little-endian readers/writers for exact 51,574-byte `SAVE.000` round-trips.
- `ScopeExit<Fn>` + `make_scope_exit` (`include/core/scope_guard.hpp`) — `[[nodiscard]]` generic RAII scope guard.
- `ScopedAssetPtr<T>` (`include/render/asset_store.hpp`) — non-copyable, movable RAII pointer over `AssetStore::alloc`/`realloc`/`free`.
- `ScopedCursorHide` (`include/ui/mouse_cursor.hpp`) — non-copyable, non-movable on-screen cursor guard using `std::uncaught_exceptions()` to restore `cursor.busy` without drawing Mode 13h pixels during `GameExit` text-mode unwinds.

### Compile-Time 4-Tier `CPPFLAGS` Boundaries (`Makefile`)

1. **Tier 1 (`CORE_CPPFLAGS = -Iinclude/core -Isrc/plat/fs`):** `src/core/*.cpp` → `libstronghold_core.a`. Physically cannot include `IVideo`, `IInput`, `IAudio`, `AssetStore`, `HudState`, `MouseCursor`, `render/`, `ui/`, or `game_app.hpp`. Verified standalone by `tests/test_core_sim.cpp` linked **only** against `libstronghold_core.a` + `plat_fs_host.o`.
2. **Tier 2 (`RENDER_CPPFLAGS = -Iinclude/core -Iinclude/render -Isrc/plat -Isrc/plat/fs`):** `src/render/*.cpp`. Physically cannot include `include/ui/` or `game_app.hpp`; contains zero `const_cast` and zero input/wait loops.
3. **Tier 3 (`UI_CPPFLAGS = -Iinclude/core -Iinclude/render -Iinclude/ui -Isrc/plat -Isrc/plat/fs`):** `src/ui/*.cpp` and platform backends. Omits `-Iinclude` so `src/ui/` physically cannot `#include "game_app.hpp"`.
4. **Tier 4 (`APP_CPPFLAGS = -Iinclude $(UI_CPPFLAGS)`):** Used **only** for `src/main.cpp`, `src/plat/host/host_driver.cpp`, and `tests/test_dat_load.cpp`.

- **Platform Layer (`src/plat/`)**:
  - `src/plat/fs/i_file_system.hpp` — Dedicated pure-virtual `IFileSystem` header accessible to Tier 1 (`src/core/`).
  - `src/plat/platform.hpp`, `plat_{video,input,audio}.hpp` — Pure-virtual `IVideo`, `IInput`, `IAudio` interfaces grouped with `IFileSystem` in `struct Platform`.
  - `src/plat/dos/` — 32-bit DJGPP DOS backend (`DosVideo`, `DosInput`, `DosFileSystem`, `Ail32Audio` via `extern "C"` Miles AIL/32 Sound Blaster/AdLib drivers).
  - `src/plat/host/` — Headless host test backend (`HostVideo`, `HostInput` + `IHostHook`, `HostFileSystem`, `NullAudio`, and `HostDriver` in `host_driver.cpp`).

## Dual-Target C++26 Build, Verification & Play

Stronghold builds with `-std=c++26 -Wall -Wextra -Werror` targeting both a 32-bit protected-mode MS-DOS executable (DJGPP `g++` 14.2.0 + embedded `CWSDSTUB` + Miles AIL/32 audio) and a headless host test binary (Clang++ 17.0.0 + ASan/UBSan).

### 1. Toolchain Setup (one-time)

Install the DJGPP cross-compiler (`i586-pc-msdosdjgpp-g++`), `CWSDPMI`/`CWSDSTUB`, `JWasm`, and Miles AIL/32 WR drivers into the gitignored `toolchain/` directory:

```bash
./tools/setup_djgpp.sh
```

### 2. Build Targets

```bash
make host                      # Build build/host/strong_test + libstronghold_core.a (Clang++ C++26 ASan + UBSan)
make dos32                     # Build build/dos32/STRONG.EXE + libstronghold_core.a (DJGPP g++ C++26 + CWSDSTUB + AIL/32)
make dos32 DOS32_NULL_AUDIO=1  # Silent DOS32 fallback build (no AIL/32 or JWasm required)
```

### 3. Verification & Interactive Play

```bash
make test      # Run all 5 host C++26 unit tests (incl. standalone headless test_core_sim) under ASan + UBSan
make verify    # Build host + dos32, run 5 unit tests, host E2E suite, and DOSBox-X 32-bit verification
make play32    # Stage and launch build/dos32/STRONG.EXE interactively in DOSBox-X
```

### 4. Runtime Files (32-bit DOS)

Run `STRONG.EXE` with the current working directory set to the game directory containing:

- `STRONG.DAT` — Original game asset archive (from `original/`).
- `A32*.DLL` — Miles AIL/32 WR audio driver DLLs (`A32SBPDG.DLL`, `A32SBDG.DLL`, `A32SP2FM.DLL`, `A32SBFM.DLL`, `A32ADLIB.DLL`) for Sound Blaster / AdLib audio.
- `SAMPLE.OPL` (or `SAMPLE.AD`) — FM timbre library used by the AIL/32 XMIDI driver.
- `STRONG.SAV/` — Configuration (`GAME.CFG`) and save slots (`SAVE.000`–`SAVE.999`), created automatically on first configuration if absent.

`CWSDSTUB` is embedded in `build/dos32/STRONG.EXE`, so no external `CWSDPMI.EXE` is required at runtime.
