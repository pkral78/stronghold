# Stronghold (1993, SSI) — Reverse Engineering & Decompilation

Reverse engineering and clean C source reconstruction of *Dungeons & Dragons: Stronghold: Kingdom Simulator* (1993, Stormfront Studios / Strategic Simulations, Inc.), with the goal of:

1. **Phase 1 — Reconstruct compilable C sources** matching the original 16-bit MS-DOS `STRONG.EXE` (Borland C++ 1991, VROOMM `FBOV` overlays).
2. **Phase 2 — Modern native port & enhancements** running natively without DOS emulation.

> **Note:** Original copyrighted game binaries and data (`STRONG.EXE`, `STRONG.DAT`, `STRONG.SAV/`) are excluded via `.gitignore` and must be provided from your own legal copy under `original/`.

## Directory Layout

- `original/` *(gitignored)* — Your legal copy of the original game files.
- `include/` — Portable C11 public headers organized by subsystem.
- `src/` — Portable flat C11 game sources and platform backends (`src/plat/dos/`, `src/plat/host/`).
- `tests/` — Host C unit tests and Python end-to-end verification suite.
- `tools/` — DJGPP/AIL32 toolchain setup, golden capture, and DOSBox-X 32-bit launcher/verification scripts.
- `docs/` — Binary format notes, segment maps, and reverse-engineering findings.
- `dosbox/` — DOSBox-X reference/debugging configuration.

### Codebase Structure

- **Headers (`include/`)**:
  - `types.h` / `endian.h` — Fixed-width integer aliases (`u8`..`i32`), `PACKED`/`STATIC_ASSERT`, and explicit little-endian readers/writers.
  - `keys.h` — Named BIOS INT 16h keycode constants (`KEY_*`) and synthetic dialog mouse-click event codes.
  - `game_types.h` — Screen geometry constants, named bitmask constants (`BLDG_FLAG_*`, `UDEF1/2/3_*`, `UNIT_*`, `SHEET_*`, `REG_FLAG_*`, `TILE_ACT_*`, `ENT_STATUS_*`, `BQ_FLAG_*`), binary-exact save/archive structs (`Unit`, `Region`, `TileDef`, `TileOrderRec`, `BuildQueueEntry`, `FontData`, `SoundHdr`), and runtime structs (`DisplayEntity`, `BldgDef`, `UnitDef`, `AnimSpec`, `SpellDef`).
  - `gfx.h`, `audio.h`, `io.h`, `sim.h`, `ui.h` — Subsystem prototype headers (included together via umbrella header `strong.h`).
  - `globals.h` — Shared global state grouped by subsystem (video/projection, input/cursor, world/map, units/entities/battle, economy/construction, audio/assets, UI/dialogs).
- **Platform Layer (`src/plat/`)**:
  - `plat_{video,input,audio,fs}.h` — Minimal backend contracts for 320x200x256 video, keyboard/mouse/timer input (including `plat_idle()` event-loop hook), PCM/XMIDI audio, and POSIX-like file I/O.
  - `src/plat/dos/` — 32-bit DJGPP DOS backend (VGA Mode 13h, BIOS/INT 33h input, Miles AIL/32 Sound Blaster/AdLib audio, DOS filesystem).
  - `src/plat/host/` — Headless host test backend (`host_driver.c`, offscreen framebuffer, scripted input, null audio, case-insensitive filesystem shim).
- **Domain Modules (`src/`)**:
  - *Rendering & Media*: `gfx_prim.c`, `gfx_rle.c`, `gfx_geom.c`, `gfx_fli.c`, `sprite_blit.c`, `font_msg.c`, `mouse_cursor.c`, `lbm_loader.c`, `render_3d.c`, `render_2d.c`, `cutscene_fade.c`, `video_fli.c`.
  - *World, Simulation & Combat*: `main.c`, `world_gen.c`, `sim_orders.c`, `pathfind.c`, `unit_mgr.c`, `entity_anim.c`, `battle_ai.c`, `battle_offscreen.c`, `spells.c`, `ai_strategy.c`, `enemy_spawn.c`, `seasons_victory.c`, `visibility_cmd.c`.
  - *Economy & Construction*: `economy.c`, `construction.c`, `stronghold_place.c`, `build_menu.c`, `build_select.c`.
  - *UI, Menus & Progression*: `hud_input.c`, `combat_hud.c`, `ui_dialog.c`, `ui_menu.c`, `ui_kingdom.c`, `ui_unit_card.c`, `ui_inspector.c`, `advisor_help.c`, `highscores.c`, `title_demo.c`.
  - *Assets, Persistence & Data*: `resource.c`, `asset_packer.c`, `manifest_{core,bldg,ui}.c`, `save_load.c`, `config.c`, `audio.c`, `rng.c`, `globals.c`, `data_{defs,files,rules}.c`.

## `dos32` Build, Verification & Play

The `dos32` branch builds Stronghold as a portable flat C11 codebase targeting both a 32-bit protected-mode MS-DOS executable (DJGPP GCC + embedded `CWSDSTUB` + Miles AIL/32 audio) and a headless host test binary (Clang + ASan/UBSan).

### 1. Toolchain Setup (one-time)

Install the DJGPP cross-compiler (`i586-pc-msdosdjgpp-gcc`), `CWSDPMI`/`CWSDSTUB`, `JWasm`, and Miles AIL/32 WR drivers into the gitignored `toolchain/` directory:

```bash
./tools/setup_djgpp.sh
```

### 2. Build Targets

```bash
make host                      # Build build/host/strong_test (Clang ASan + UBSan)
make dos32                     # Build build/dos32/STRONG.EXE (DJGPP + CWSDSTUB + AIL/32 audio)
make dos32 DOS32_NULL_AUDIO=1  # Silent DOS32 fallback build (no AIL/32 or JWasm required)
```

### 3. Verification & Interactive Play

```bash
make test      # Run host C unit tests under Clang ASan + UBSan
make verify    # Build host + dos32, run C unit tests, host E2E suite, and DOSBox-X 32-bit verification
make play32    # Stage and launch build/dos32/STRONG.EXE interactively in DOSBox-X
```

### 4. Runtime Files (32-bit DOS)

Run `STRONG.EXE` with the current working directory set to the game directory containing:

- `STRONG.DAT` — Original game asset archive (from `original/`).
- `A32*.DLL` — Miles AIL/32 WR audio driver DLLs (`A32SBPDG.DLL`, `A32SBDG.DLL`, `A32SP2FM.DLL`, `A32SBFM.DLL`, `A32ADLIB.DLL`) for Sound Blaster / AdLib audio.
- `SAMPLE.OPL` (or `SAMPLE.AD`) — FM timbre library used by the AIL/32 XMIDI driver.
- `STRONG.SAV/` — Configuration (`GAME.CFG`) and save slots (`SAVE.000`–`SAVE.999`), created automatically on first configuration if absent.

`CWSDSTUB` is embedded in `build/dos32/STRONG.EXE`, so no external `CWSDPMI.EXE` is required at runtime.
