# Stronghold (1993, SSI) — Reverse Engineering & Decompilation

Reverse engineering and clean C source reconstruction of *Dungeons & Dragons: Stronghold: Kingdom Simulator* (1993, Stormfront Studios / Strategic Simulations, Inc.), with the goal of:

1. **Phase 1 — Reconstruct compilable C sources** matching the original 16-bit MS-DOS `STRONG.EXE` (Borland C++ 1991, VROOMM `FBOV` overlays).
2. **Phase 2 — Modern native port & enhancements** running natively without DOS emulation.

> **Note:** Original copyrighted game binaries and data (`STRONG.EXE`, `STRONG.DAT`, `STRONG.SAV/`) are excluded via `.gitignore` and must be provided from your own legal copy under `original/`.

## Directory Layout

- `original/` *(gitignored)* — Your legal copy of the original game files.
- `tools/` — Reverse-engineering, FBOV overlay inspection, asset inspection, and verification scripts.
- `docs/` — Binary format notes, segment maps, and reverse-engineering findings.
- `dosbox/` — DOSBox-X reference/debugging configuration.
- `src/` — Portable flat C11 game sources and platform backends (`src/plat/dos/`, `src/plat/host/`).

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
