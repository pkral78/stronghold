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
- `src/` — Reconstructed C source files (Phase 1).
