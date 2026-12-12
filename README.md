# Stronghold (1993, SSI) — Modern C++26 Reconstruction

Reverse engineering and clean Modern C++26 (`-std=c++26`) 3-layer OOP reconstruction of *Dungeons & Dragons: Stronghold: Kingdom Simulator* (1993, Stormfront Studios / Strategic Simulations, Inc.), with the goal of:

1. **Phase 1 — Reconstruct clean, portable C++26 sources** matching the original 16-bit MS-DOS `STRONG.EXE` (Borland C++ 1991, VROOMM `FBOV` overlays) at **100.0000%** pixel, palette, and 51,574-byte `SAVE.000` parity.
2. **Phase 2 — Modern native desktop port & enhancements** (CMake + SDL2 / HD renderer & UI built cleanly on top of the headless `libstronghold_core.a` engine).

> **Note:** Original copyrighted game binaries and data (`STRONG.EXE`, `STRONG.DAT`, `STRONG.SAV/`) are excluded via `.gitignore` and must be provided from your own legal copy under `original/`.

## Directory Layout

- `original/` *(gitignored)* — Your legal copy of the original game files.
- `include/` — Top-level composition root (`game_app.hpp`, umbrella `strong.hpp`) and strict layer headers:
  - `include/core/` — Headless engine contracts, domain data types, `GameEngine`, `WorldState`, `BattleScene`, `BattleFrameSnapshot`, `EngineConfig`, `IGameEvents`, `IViewQuery`, `Rng`, immutable data tables.
  - `include/render/` — Read-only rendering interfaces (`GameRenderer`, `Terrain3DRenderer`, `Map2DRenderer`, `EntityRenderer`, `HudRenderer`), `AssetStore`, `HudState`, `gfx.hpp`, `asset_types.hpp`.
  - `include/ui/` — Interactive controller & frontend headers (`UiController`, `ClassicGameEvents`, `ClassicViewQuery`, `AudioEngine`, `MouseCursor`, `Key`, `ui.hpp`).
- `src/` — Thin `main.cpp` composition root, 3 strict OOP layers (`src/core/`, `src/render/`, `src/ui/`), and platform backends (`src/plat/fs/`, `src/plat/dos/`, `src/plat/host/`).
- `tests/` — Host C++26 unit tests (`test_plat`, `test_gfx_rng`, `test_dat_load`, `test_cursor_sync`, standalone headless `test_core_sim`) and Python end-to-end verification suite.
- `tools/` — DJGPP/AIL32 toolchain setup, golden capture, and DOSBox-X 32-bit launcher/verification scripts.
- `docs/` — Binary format notes, architecture design specs, segment maps, and reverse-engineering findings.
- `dosbox/` — DOSBox-X reference/debugging configuration.

## 3-Layer OOP Architecture (`namespace stronghold`)

Stronghold is split into **three compile-time enforced OOP layers** composed under a single non-copyable root object (`GameApp`) with zero mutable game globals and strict acyclic RAII destruction order. Normal exits, `GameExit` fatal unwinds, and `DriverExit` unwinds destruct every subsystem cleanly (`ui` → `renderer` → `cursor` → `engine` → `events` → `view_query` → `audio` → `hud` → `assets` → `Platform&`).

```
GameApp (composition root in include/game_app.hpp & src/main.cpp)
 ├── Platform&         plat        // IVideo, IInput, IFileSystem, IAudio
 ├── AssetStore        assets      // RAII STRONG.DAT archive, directory, fonts, sprites, anim caches
 ├── HudState          hud         // 3D/2D camera view rects, projection LUTs, wall columns, animations
 ├── AudioEngine       audio       // PCM/XMIDI playback & isolated audio_rng_ (destroyed before AssetStore)
 ├── ClassicViewQuery  view_query  // Read-only IViewQuery bridge (HudState, IInput ticks, STRONG.DAT strides)
 ├── ClassicGameEvents events      // One-way semantic IGameEvents observer (unbound before teardown)
 ├── GameEngine        engine      // Layer 1 (libstronghold_core.a): isolated Rng, WorldState, BattleScene
 ├── MouseCursor       cursor      // 17x17 save-under compositing, hit testing, polling
 ├── GameRenderer      renderer    // Layer 2 (read-only): isolated visual_rng_, Terrain3D/Map2D/Entity/Hud
 └── UiController      ui          // Layer 3 (interactive): main loop, key/click dispatch, menus/dialogs/cutscenes
```

### Compile-Time Layer Boundaries (`Makefile`)

1. **Layer 1 — Headless Core Engine (`src/core/` → `libstronghold_core.a`, `CORE_CPPFLAGS = -Iinclude/core -Isrc/plat/fs`)**
   - Physically cannot include `IVideo`, `IInput`, `IAudio`, `AssetStore`, `HudState`, `MouseCursor`, `render/`, or `ui/`.
   - Owns its own **isolated simulation `Rng`**, `EngineConfig` (including serialized `u8` `msg_delay`, `victory_msg_delay`, `hud_dirty`), `WorldState` (maps, `Unit`s, RAII `Region`s, `TileDef`s, `TileOrderRec`s, `BuildQueue`, `spawn_params`), `BattleScene`, and pre-mutation `BattleFrameSnapshot`.
   - Communicates outward exclusively via semantic `IGameEvents` (no-op `NullGameEvents` in headless runs) and reads viewport/clock/stride metrics via read-only `IViewQuery` (`HeadlessViewQuery` in headless runs).
   - Verified standalone by `tests/test_core_sim.cpp`, linked **only** against `libstronghold_core.a` + `plat_fs_host.o` (zero video, input, audio, or `STRONG.DAT`).
   - Modules (24): `game_engine.cpp`, `rng.cpp`, `data_{defs,files,rules}.cpp`, `terrain_query.cpp`, `core_helpers.cpp`, `pathfind.cpp`, `world_gen.cpp`, `construction.cpp`, `stronghold_place.cpp`, `economy.cpp`, `ai_strategy.cpp`, `enemy_spawn.cpp`, `seasons_victory.cpp`, `save_load.cpp`, `combat_rules.cpp`, `battle_entities.cpp`, `battle_ai.cpp`, `battle_offscreen.cpp`, `spells.cpp`, `unit_mgr.cpp`, `unit_commands.cpp`, `sim_orders.cpp`.

2. **Layer 2 — Read-Only Rendering & Asset Layer (`src/render/`, `RENDER_CPPFLAGS = -Iinclude/core -Iinclude/render -Isrc/plat -Isrc/plat/fs`)**
   - Physically cannot include any `include/ui/` headers and contains zero `const_cast` and zero interactive input/wait loops.
   - `GameRenderer` owns its own **isolated `visual_rng_`** (noise LUT, dying-entity pixel dissolve, web-beam variation, construction sprite variation) and composes `Terrain3DRenderer`, `Map2DRenderer`, `EntityRenderer`, and `HudRenderer` reading strictly `const WorldState&`, `const BattleScene&`, `const EngineConfig&`, and `const BattleFrameSnapshot&`.
   - Modules (21): `game_renderer.cpp`, `terrain_3d_renderer.cpp`, `map_2d_renderer.cpp`, `render_bldg.cpp`, `entity_renderer.cpp`, `hud_renderer.cpp`, `projection.cpp`, `gfx_{prim,geom,rle,fli}.cpp`, `lbm_loader.cpp`, `sprite_blit.cpp`, `font_render.cpp`, `palette_fade.cpp`, `resource.cpp`, `asset_packer.cpp`, `manifest_{core,bldg,ui}.cpp`, `unit_anims.cpp`.

3. **Layer 3 — Interactive UI, Audio, Cursor & Composition (`src/ui/` + `src/main.cpp`, `UI_CPPFLAGS`)**
   - `UiController`, `ClassicGameEvents`, and `ClassicViewQuery` (`ui_controller.cpp`) drive the main loop, input/camera commands, menus, dialogs, cutscenes, FLI playback, `AudioEngine` (with its own **isolated `audio_rng_`**), and `MouseCursor`.
   - Modules (21 + `src/main.cpp`): `ui_controller.cpp`, `app_boot.cpp`, `audio.cpp`, `mouse_cursor.cpp`, `config.cpp`, `msg_wait.cpp`, `cutscene_player.cpp`, `fli_player.cpp`, `combat_hud_input.cpp`, `cmd_controller.cpp`, `hud_input.cpp`, `ui_dialog.cpp`, `ui_kingdom.cpp`, `ui_menu.cpp`, `ui_unit_card.cpp`, `ui_inspector.cpp`, `build_select.cpp`, `build_menu.cpp`, `highscores.cpp`, `advisor_help.cpp`, `title_demo.cpp`.

- **Platform Layer (`src/plat/`)**:
  - `src/plat/fs/i_file_system.hpp` — Dedicated pure-virtual `IFileSystem` header accessible to Layer 1 (`src/core/`).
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
