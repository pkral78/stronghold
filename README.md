# Stronghold (1993, SSI) — Modern C++26 Reconstruction

Reverse engineering and clean Modern C++26 (`-std=c++26`) OOP reconstruction of *Dungeons & Dragons: Stronghold: Kingdom Simulator* (1993, Stormfront Studios / Strategic Simulations, Inc.), with the goal of:

1. **Phase 1 — Reconstruct clean, portable C++26 sources** matching the original 16-bit MS-DOS `STRONG.EXE` (Borland C++ 1991, VROOMM `FBOV` overlays) at **100.0000%** pixel, palette, and 51,574-byte `SAVE.000` parity.
2. **Phase 2 — Modern native desktop port & enhancements** (CMake + SDL2 backend implementing `IVideo`/`IInput`/`IFileSystem`/`IAudio`).

> **Note:** Original copyrighted game binaries and data (`STRONG.EXE`, `STRONG.DAT`, `STRONG.SAV/`) are excluded via `.gitignore` and must be provided from your own legal copy under `original/`.

## Directory Layout

- `original/` *(gitignored)* — Your legal copy of the original game files.
- `include/` — Portable C++26 headers organized by domain class and subsystem (`namespace stronghold`).
- `src/` — Portable C++26 game sources and platform backends (`src/plat/dos/`, `src/plat/host/`).
- `tests/` — Host C++26 unit tests (`test_plat`, `test_gfx_rng`, `test_dat_load`, `test_cursor_sync`) and Python end-to-end verification suite.
- `tools/` — DJGPP/AIL32 toolchain setup, golden capture, and DOSBox-X 32-bit launcher/verification scripts.
- `docs/` — Binary format notes, architecture design specs, segment maps, and reverse-engineering findings.
- `dosbox/` — DOSBox-X reference/debugging configuration.

### OOP Architecture (`namespace stronghold`)

All game state is owned by a single non-copyable root object (`GameApp`) with zero mutable game globals and strict RAII destruction order. Fatal and normal exits unwind via a dedicated `GameExit` exception caught at the application boundary so every subsystem destructor (including DOS audio/mouse hardware teardown) runs cleanly.

```
GameApp (root owner — passed by reference through gameplay loops)
 ├── Platform&       plat      // IVideo, IInput, IFileSystem, IAudio
 ├── Rng             rng       // 6-byte lagged-Fibonacci PRNG (bit-exact vs v1.0)
 ├── AssetStore      assets    // RAII STRONG.DAT archive, directory, fonts, sprites, anim caches
 ├── WorldState      world     // maps, Units, RAII Regions, TileDefs, TileOrderRecs, BuildQueue, calendar
 ├── BattleScene     battle    // DisplayEntity pool[24], air/ground collision grids, combat/FX state
 ├── HudState        hud       // 3D/2D camera, projection LUTs, view rects, message bar, animations, config
 ├── AudioEngine     audio     // PCM/XMIDI playback & ambient polling (destroyed before AssetStore)
 └── MouseCursor     cursor    // 17x17 save-under compositing, hit testing, polling (destroyed first)
```

- **Core Headers (`include/`)**:
  - `types.hpp` / `endian.hpp` — Fixed-width integer aliases (`u8`..`i32`), `PACKED`/`STATIC_ASSERT`, explicit little-endian helpers, and `ENABLE_BITMASK_OPS` (`constexpr` bitwise operators + `any`/`has_flag`/`has_all`/`to_raw` for strong `enum class` bitmasks).
  - `keys.hpp` — Strong `enum class Key : u16` BIOS INT 16h keycodes and synthetic dialog mouse-click events (`to_key`, `key_raw`, `key_ascii`).
  - `game_types.hpp` — Screen geometry, `GameExit` / `IFatalHandler`, strong `enum class` flag bitmasks (`BldgFlag`, `UnitStatus`, `UnitTrait`, `UnitOrder`, `RegionFlag`, `SheetFlag`, `BuildQueueFlag`, `EntStatus`), binary-exact packed records with zero-overhead domain methods (`Unit`, `Region`, `TileDef`, `TileOrderRec`, `BuildQueueEntry`, `FontData`, `SoundHdr`), and runtime records (`DisplayEntity`, `BldgDef`, `UnitDef`, `AnimSpec`, `SpellDef`).
  - `game_app.hpp`, `rng.hpp`, `asset_store.hpp`, `world_state.hpp`, `battle_scene.hpp`, `hud_state.hpp`, `audio.hpp`, `mouse_cursor.hpp`, `data_tables.hpp` — Domain subsystem classes and immutable `const`/`constexpr` static data tables (`kUnitDefs`, `kBldgDefs`, `kAnimSpecs`, `kFxAnims`, `kSpells`, `kXpTables`, `kFileNames`).
  - `gfx.hpp`, `io.hpp`, `sim.hpp`, `ui.hpp` — Subsystem module headers bundled by umbrella header `strong.hpp`.
- **Platform Layer (`src/plat/`)**:
  - `platform.hpp`, `plat_{video,input,audio,fs}.hpp` — Pure virtual C++ interfaces (`IVideo`, `IInput`, `IFileSystem`, `IAudio`) grouped in `struct Platform`.
  - `src/plat/dos/` — 32-bit DJGPP DOS backend (`DosVideo`, `DosInput`, `DosFileSystem`, `Ail32Audio` via `extern "C"` Miles AIL/32 Sound Blaster/AdLib drivers).
  - `src/plat/host/` — Headless host test backend (`HostVideo`, `HostInput` + `IHostHook`, `HostFileSystem`, `NullAudio`, and `HostDriver` in `host_driver.cpp`).
- **Domain Modules (`src/`)**:
  - *Rendering & Media*: `gfx_prim.cpp`, `gfx_rle.cpp`, `gfx_geom.cpp`, `gfx_fli.cpp`, `sprite_blit.cpp`, `font_msg.cpp`, `mouse_cursor.cpp`, `lbm_loader.cpp`, `render_3d.cpp`, `render_2d.cpp`, `cutscene_fade.cpp`, `video_fli.cpp`.
  - *World, Simulation & Combat*: `main.cpp`, `world_gen.cpp`, `sim_orders.cpp`, `pathfind.cpp`, `unit_mgr.cpp`, `entity_anim.cpp`, `battle_ai.cpp`, `battle_offscreen.cpp`, `spells.cpp`, `ai_strategy.cpp`, `enemy_spawn.cpp`, `seasons_victory.cpp`, `visibility_cmd.cpp`.
  - *Economy & Construction*: `economy.cpp`, `construction.cpp`, `stronghold_place.cpp`, `build_menu.cpp`, `build_select.cpp`.
  - *UI, Menus & Progression*: `hud_input.cpp`, `combat_hud.cpp`, `ui_dialog.cpp`, `ui_menu.cpp`, `ui_kingdom.cpp`, `ui_unit_card.cpp`, `ui_inspector.cpp`, `advisor_help.cpp`, `highscores.cpp`, `title_demo.cpp`.
  - *Assets, Persistence & Data*: `resource.cpp`, `asset_packer.cpp`, `manifest_{core,bldg,ui}.cpp`, `save_load.cpp`, `config.cpp`, `audio.cpp`, `rng.cpp`, `data_{defs,files,rules}.cpp`.

## Dual-Target C++26 Build, Verification & Play

Stronghold builds with `-std=c++26 -Wall -Wextra -Werror` targeting both a 32-bit protected-mode MS-DOS executable (DJGPP `g++` 14.2.0 + embedded `CWSDSTUB` + Miles AIL/32 audio) and a headless host test binary (Clang++ 17.0.0 + ASan/UBSan).

### 1. Toolchain Setup (one-time)

Install the DJGPP cross-compiler (`i586-pc-msdosdjgpp-g++`), `CWSDPMI`/`CWSDSTUB`, `JWasm`, and Miles AIL/32 WR drivers into the gitignored `toolchain/` directory:

```bash
./tools/setup_djgpp.sh
```

### 2. Build Targets

```bash
make host                      # Build build/host/strong_test (Clang++ C++26 ASan + UBSan)
make dos32                     # Build build/dos32/STRONG.EXE (DJGPP g++ C++26 + CWSDSTUB + AIL/32 audio)
make dos32 DOS32_NULL_AUDIO=1  # Silent DOS32 fallback build (no AIL/32 or JWasm required)
```

### 3. Verification & Interactive Play

```bash
make test      # Run host C++26 unit tests under Clang++ ASan + UBSan
make verify    # Build host + dos32, run C++26 unit tests, host E2E suite, and DOSBox-X 32-bit verification
make play32    # Stage and launch build/dos32/STRONG.EXE interactively in DOSBox-X
```

### 4. Runtime Files (32-bit DOS)

Run `STRONG.EXE` with the current working directory set to the game directory containing:

- `STRONG.DAT` — Original game asset archive (from `original/`).
- `A32*.DLL` — Miles AIL/32 WR audio driver DLLs (`A32SBPDG.DLL`, `A32SBDG.DLL`, `A32SP2FM.DLL`, `A32SBFM.DLL`, `A32ADLIB.DLL`) for Sound Blaster / AdLib audio.
- `SAMPLE.OPL` (or `SAMPLE.AD`) — FM timbre library used by the AIL/32 XMIDI driver.
- `STRONG.SAV/` — Configuration (`GAME.CFG`) and save slots (`SAVE.000`–`SAVE.999`), created automatically on first configuration if absent.

`CWSDSTUB` is embedded in `build/dos32/STRONG.EXE`, so no external `CWSDPMI.EXE` is required at runtime.
