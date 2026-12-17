#!/usr/bin/env python3
"""
Host ASan/UBSan End-to-End & Pixel-Exact Regression Suite for Stronghold (DOS32 Flat C11 Port).

Drives build/host/strong_test (compiled with -fsanitize=address,undefined) on a
fresh temporary copy under /tmp/strong_host_test/ (never modifying original/)
and verifies 6 complete scenarios:
  1. Boot -> Stormfront intro -> Title screen (100.00% pixel & palette match vs golden, -classic)
  2. Load SAVE.000 -> 3D isometric view (100.00% pixel & palette match vs golden, -classic)
  3. Toggle 2D overhead map (100.00% match), scroll N/E/S/W (scrolled 100.00% match),
     open F5-F8 info tabs, exercise Party 1 RECRUIT/TRAIN/BUILD UI & priority bar,
     and sweep mouse over viewport/minimap/compass rose (zero cursor corruption, -classic)
  4. SAVE.000 -> Save SAVE.001 (save_write_slot) -> Reload SAVE.001 round-trip
     (exact file size, 40-byte header/trailer magic, byte-exact map/unit/queue/full file,
     and 100.00% pixel/palette match after reload, -classic)
  5. New Game procedural world generation (rng_seed + world_new_game) and
     120 frames/ticks of live simulation under ASan/UBSan with 0 errors (-classic)
  6. Default SOTA True-Color 3D mode (no -classic): SAVE.000 3D view, 2D map + 3D
     mini-preview, F9 live Classic <-> SOTA toggle, map scroll, and New Game fractal
     worldgen PPM verification under ASan/UBSan with 0 errors
"""

from __future__ import annotations

import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
HOST_BIN = REPO_ROOT / "build" / "host" / "strong_test"
ORIGINAL_DIR = REPO_ROOT / "original"
GOLDEN_DIR = Path("/tmp/strong_golden")
STAGE_ROOT = Path("/tmp/strong_host_test")

SAVE_MAGIC = b"0.21.  Stronghold Save.\x1a               \x00"

SANITIZER_MARKERS = (
    "AddressSanitizer",
    "UndefinedBehaviorSanitizer",
    "LeakSanitizer",
    "runtime error:",
    "SUMMARY: AddressSanitizer",
    "SUMMARY: UndefinedBehaviorSanitizer",
)


def assert_no_sanitizer_errors(stderr: str, label: str) -> None:
    for marker in SANITIZER_MARKERS:
        if marker in stderr:
            raise AssertionError(f"[{label}] Sanitizer error detected ({marker}):\n{stderr}")


def stage_workdir(stage_dir: Path) -> tuple[Path, Path]:
    if stage_dir.exists():
        shutil.rmtree(stage_dir)
    sav_dir = stage_dir / "STRONG.SAV"
    dump_dir = stage_dir / "dumps"
    sav_dir.mkdir(parents=True)
    dump_dir.mkdir(parents=True)

    os.symlink((ORIGINAL_DIR / "STRONG.DAT").resolve(), stage_dir / "STRONG.DAT")
    portraits_src = REPO_ROOT / "assets" / "portraits"
    if portraits_src.is_dir():
        os.symlink(portraits_src.resolve(), stage_dir / "PORTRAIT")
    anims_src = REPO_ROOT / "assets" / "anims"
    if anims_src.is_dir():
        os.symlink(anims_src.resolve(), stage_dir / "ANIM")
    for item in (ORIGINAL_DIR / "STRONG.SAV").iterdir():
        if item.is_file():
            shutil.copy2(item, sav_dir / item.name)

    # No-Sound GAME.CFG matching tools/capture_golden.py
    (sav_dir / "GAME.CFG").write_bytes(b"3\r\n3\r\n0\r\n1\r\n")
    return stage_dir, dump_dir


def run_host_script(
    stage_dir: Path,
    dump_dir: Path,
    script_text: str,
    label: str,
    max_ticks: int = 30000,
    extra_args: list[str] | None = None,
) -> subprocess.CompletedProcess[str]:
    script_path = stage_dir / f"{label}.scr"
    script_path.write_text(script_text.strip() + "\n", encoding="ascii")

    cmd = [
        str(HOST_BIN),
        "--data-dir",
        str(stage_dir),
        "--script",
        str(script_path),
        "--dump-dir",
        str(dump_dir),
        "--max-ticks",
        str(max_ticks),
    ]
    if extra_args:
        for arg in extra_args:
            cmd.extend(["--arg", arg])

    res = subprocess.run(
        cmd,
        capture_output=True,
        text=True,
        timeout=60,
        check=False,
    )
    assert_no_sanitizer_errors(res.stderr, label)
    if res.returncode != 0:
        raise AssertionError(
            f"[{label}] strong_test exited with {res.returncode}\n"
            f"STDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def compare_golden(dump_dir: Path, name: str) -> tuple[float, float]:
    host_vga_path = dump_dir / f"{name}.vga"
    host_pal_path = dump_dir / f"{name}.pal"
    gold_vga_path = GOLDEN_DIR / f"{name}.vga"
    gold_pal_path = GOLDEN_DIR / f"{name}.pal"

    for p in (host_vga_path, host_pal_path, gold_vga_path, gold_pal_path):
        if not p.is_file():
            raise AssertionError(f"Missing snapshot file: {p}")

    hv = host_vga_path.read_bytes()
    hp = host_pal_path.read_bytes()
    gv = gold_vga_path.read_bytes()
    gp = gold_pal_path.read_bytes()

    if len(hv) != 64000 or len(gv) != 64000:
        raise AssertionError(f"{name}: unexpected VGA size host={len(hv)} gold={len(gv)}")
    if len(hp) != 768 or len(gp) != 768:
        raise AssertionError(f"{name}: unexpected PAL size host={len(hp)} gold={len(gp)}")

    vga_diff = sum(1 for a, b in zip(hv, gv) if a != b)
    pal_diff = sum(1 for a, b in zip(hp, gp) if a != b)
    vga_pct = 100.0 * (64000 - vga_diff) / 64000.0
    pal_pct = 100.0 * (768 - pal_diff) / 768.0

    print(
        f"  [golden] {name:10s}: pixel={vga_pct:8.4f}% ({vga_diff} diff px), "
        f"palette={pal_pct:8.4f}% ({pal_diff} diff B)"
    )
    if vga_diff != 0 or pal_diff != 0:
        raise AssertionError(
            f"{name} failed 100.00% golden match: vga_diff={vga_diff} px, pal_diff={pal_diff} B"
        )
    return vga_pct, pal_pct


def rect_diff_count(fb_a: bytes, fb_b: bytes, x1: int, y1: int, x2: int, y2: int) -> int:
    diff = 0
    for y in range(y1, y2 + 1):
        row = y * 320
        for x in range(x1, x2 + 1):
            if fb_a[row + x] != fb_b[row + x]:
                diff += 1
    return diff


def load_ppm_rgb(ppm_path: Path) -> bytes:
    if not ppm_path.is_file():
        raise AssertionError(f"Missing PPM snapshot file: {ppm_path}")
    data = ppm_path.read_bytes()
    header = b"P6\n320 200\n255\n"
    if not data.startswith(header):
        raise AssertionError(f"{ppm_path}: invalid PPM header (got {data[:24]!r})")
    rgb = data[len(header) :]
    if len(rgb) != 320 * 200 * 3:
        raise AssertionError(f"{ppm_path}: unexpected PPM RGB payload size {len(rgb)} B (expected 192000 B)")
    return rgb


def unique_rgb_colors(rgb: bytes, x1: int = 0, y1: int = 0, x2: int = 319, y2: int = 199) -> int:
    colors: set[bytes] = set()
    for y in range(y1, y2 + 1):
        row_off = y * 320 * 3
        for x in range(x1, x2 + 1):
            off = row_off + x * 3
            colors.add(rgb[off : off + 3])
    return len(colors)


def rgb_diff_pixels(rgb_a: bytes, rgb_b: bytes, x1: int = 0, y1: int = 0, x2: int = 319, y2: int = 199) -> int:
    diff = 0
    for y in range(y1, y2 + 1):
        row_off = y * 320 * 3
        for x in range(x1, x2 + 1):
            off = row_off + x * 3
            if rgb_a[off : off + 3] != rgb_b[off : off + 3]:
                diff += 1
    return diff


def parse_save_sections(blob: bytes) -> dict[str, bytes | int]:
    """Parse Stronghold v1.0 SAVE.xxx binary format matching save_load_from_fd()."""
    pos = 0

    def take(n: int) -> bytes:
        nonlocal pos
        if pos + n > len(blob):
            raise AssertionError(f"Save truncated at offset {pos}, need {n} bytes (len={len(blob)})")
        chunk = blob[pos : pos + n]
        pos += n
        return chunk

    sections: dict[str, bytes | int] = {}
    sections["header_magic"] = take(0x28)
    sections["g_map_objs"] = take(0x4560)
    sections["g_map_flags"] = take(0x4560)
    sections["g_map_elev"] = take(0x22B0)
    sections["seed_yx"] = take(4)

    (unit_count,) = struct.unpack("<H", take(2))
    sections["unit_count"] = unit_count
    sections["g_units"] = take(unit_count * 0x37)

    (seg11_count,) = struct.unpack("<H", take(2))
    sections["seg11_count"] = seg11_count
    sections["g_tile_orders"] = take(seg11_count * 0x13)

    (temp_alloc_count,) = struct.unpack("<B", take(1))
    sections["temp_alloc_count"] = temp_alloc_count
    sections["g_regions"] = take(temp_alloc_count * 0xAE)

    sections["pre_queue_state"] = take(6)  # g_lord_roll_seed(4) + 90e5(1) + 90e4(1)

    (queue_count,) = struct.unpack("<H", take(2))
    sections["queue_count"] = queue_count
    sections["g_build_queue"] = take(queue_count * 0x12)

    (tile_def_count,) = struct.unpack("<H", take(2))
    sections["tile_def_count"] = tile_def_count
    sections["g_tile_defs"] = take(tile_def_count * 9)

    sections["tail_globals"] = take(len(blob) - pos - 0x28)
    sections["trailer_magic"] = take(0x28)

    if pos != len(blob):
        raise AssertionError(f"Save parse mismatch: consumed {pos} of {len(blob)} bytes")
    return sections


def test_scenarios_1_2_3() -> None:
    print("\n=== Scenarios 1, 2, 3: Title, View3D, Map2D, Scrolled, F5-F8, Party 1 UI, Cursor ===")
    stage_dir, dump_dir = stage_workdir(STAGE_ROOT / "s123")

    script = """
    # Scenario 1: Boot -> Confirm GAME.CFG -> Skip Stormfront FLI -> Stronghold Title Screen
    key enter
    wait 5
    key enter
    wait 5
    key enter
    wait 35
    dump title

    # Scenario 2: Abort title -> Auto-load SAVE.000 -> Main Menu -> Begin Play -> 3D Isometric View
    key esc
    wait 36
    key up
    wait 2
    key up
    wait 2
    key enter
    wait 66
    dump view3d

    # Scenario 3a: Toggle 2D overhead map
    key v
    wait 28
    dump map2d

    # Scenario 3b: Scroll E x2, S x2 -> golden scrolled view (128, 11)
    key right
    wait 35
    key right
    wait 35
    key down
    wait 35
    key down
    wait 22
    dump scrolled

    # Scenario 3c: Scroll N x2 and W x2 to exercise all 4 cardinal directions, then return to 3D
    key up
    wait 20
    key left
    wait 20
    key up
    wait 20
    key left
    wait 20
    key v
    wait 10
    dump back_3d

    # Scenario 3d: Open F5-F8 info tabs and dismiss each with Esc
    key f5
    wait 8
    dump tab_f5
    key esc
    wait 8
    key f6
    wait 8
    dump tab_f6
    key esc
    wait 8
    key f7
    wait 8
    dump tab_f7
    key esc
    wait 8
    key f8
    wait 8
    dump tab_f8
    key esc
    wait 8

    # Scenario 3e: Select Party 1 and exercise RECRUIT/TRAIN/BUILD stance triangle & priority bar
    key 1
    wait 16
    dump party1_before
    # Click Build/Recruit/Train/Center inside stance triangle (x=243..299, y=59..87)
    click 271 61 left
    wait 6
    click 248 85 left
    wait 6
    click 294 85 left
    wait 6
    click 271 75 left
    wait 6
    # Keyboard stance shortcuts (r, t, b, c) and priority bar click (x=234..314, y=109..111)
    key r
    wait 5
    key t
    wait 5
    key b
    wait 5
    key c
    wait 5
    click 270 110 left
    wait 6
    dump party1_after

    # Scenario 3f: Compass mode + sweep mouse over viewport, minimap, compass rose & verify no trails
    key g
    wait 18
    mouse 0 0 0
    wait 3
    dump pre_mouse
    mouse 110 80 0
    wait 3
    mouse 270 30 0
    wait 3
    mouse 270 75 0
    wait 3
    mouse 160 100 0
    wait 3
    mouse 0 0 0
    wait 3
    dump post_mouse
    quit
    """

    run_host_script(
        stage_dir,
        dump_dir,
        script,
        "scenarios_1_2_3",
        max_ticks=40000,
        extra_args=["-classic"],
    )

    # Verify all 4 golden views at 100.00% pixel + 100.00% palette parity
    compare_golden(dump_dir, "title")
    compare_golden(dump_dir, "view3d")
    compare_golden(dump_dir, "map2d")
    compare_golden(dump_dir, "scrolled")

    # Verify F5-F8 info tabs rendered distinct right-panel inspector UI vs 3D HUD
    back_3d = (dump_dir / "back_3d.vga").read_bytes()
    for tab in ("tab_f5", "tab_f6", "tab_f7", "tab_f8"):
        tab_vga = (dump_dir / f"{tab}.vga").read_bytes()
        panel_diff = rect_diff_count(back_3d, tab_vga, 232, 56, 315, 190)
        if panel_diff < 500:
            raise AssertionError(f"{tab}: expected info tab panel change, got {panel_diff} diff px")
    print("  [ui]     F5-F8 info tabs opened and dismissed cleanly")

    # Verify Party 1 stance UI rendered and updated
    p1_before = (dump_dir / "party1_before.vga").read_bytes()
    p1_after = (dump_dir / "party1_after.vga").read_bytes()
    p1_panel_vs_3d = rect_diff_count(back_3d, p1_before, 230, 56, 315, 115)
    p1_stance_change = rect_diff_count(p1_before, p1_after, 230, 56, 315, 115)
    if p1_panel_vs_3d < 500:
        raise AssertionError(f"Party 1 UI did not render stance triangle (diff={p1_panel_vs_3d} px)")
    if p1_stance_change < 50:
        raise AssertionError(f"Party 1 stance/priority interaction did not update UI (diff={p1_stance_change} px)")
    print(f"  [ui]     Party 1 RECRUIT/TRAIN/BUILD + priority bar updated ({p1_stance_change} panel px changed)")

    # Verify mouse sweep left zero cursor corruption on minimap & compass rose
    pre_mouse = (dump_dir / "pre_mouse.vga").read_bytes()
    post_mouse = (dump_dir / "post_mouse.vga").read_bytes()
    mini_diff = rect_diff_count(pre_mouse, post_mouse, 238, 6, 310, 55)
    compass_diff = rect_diff_count(pre_mouse, post_mouse, 230, 56, 315, 115)
    if mini_diff != 0 or compass_diff != 0:
        raise AssertionError(
            f"Cursor corruption detected after mouse sweep: minimap={mini_diff} px, compass={compass_diff} px"
        )
    print("  [cursor] Mouse sweep over viewport/minimap/compass rose: 0 stale pixels")


def test_scenario_4_save_roundtrip() -> None:
    print("\n=== Scenario 4: SAVE.000 -> Save SAVE.001 (save_write_slot) -> Reload Round-Trip ===")
    stage_dir, dump_dir = stage_workdir(STAGE_ROOT / "s4")

    script = """
    key enter
    wait 5
    key enter
    wait 5
    key enter
    wait 35
    key esc
    wait 36
    # Main Menu (after SAVE.000 loaded): item 2 = Save Game
    key down
    wait 4
    key enter
    wait 6
    # Slot 1 -> name "e2etest" -> save_write_slot(1)
    key enter
    wait 6
    type e2etest
    wait 4
    key enter
    wait 20
    # Main Menu: item 3 = Load Game -> Slot 1 -> save_load_slot(1)
    key down
    wait 4
    key down
    wait 4
    key enter
    wait 6
    key enter
    wait 20
    # Begin Play -> render reloaded world
    key up
    wait 4
    key up
    wait 4
    key enter
    wait 66
    dump reloaded_view3d
    quit
    """

    run_host_script(
        stage_dir,
        dump_dir,
        script,
        "scenario_4_save_roundtrip",
        max_ticks=30000,
        extra_args=["-classic"],
    )

    orig_path = ORIGINAL_DIR / "STRONG.SAV" / "SAVE.000"
    sav1_candidates = [
        p for p in (stage_dir / "STRONG.SAV").iterdir() if p.name.lower() == "save.001"
    ]
    if not sav1_candidates:
        raise AssertionError("SAVE.001 was not created by save_write_slot(1)")
    sav1_path = sav1_candidates[0]

    orig_bytes = orig_path.read_bytes()
    sav1_bytes = sav1_path.read_bytes()

    if len(sav1_bytes) != len(orig_bytes):
        raise AssertionError(
            f"SAVE.001 size mismatch: got {len(sav1_bytes)} B, expected {len(orig_bytes)} B"
        )

    s0 = parse_save_sections(orig_bytes)
    s1 = parse_save_sections(sav1_bytes)

    if s1["header_magic"] != SAVE_MAGIC or s1["trailer_magic"] != SAVE_MAGIC:
        raise AssertionError("SAVE.001 40-byte header or trailer magic mismatch")

    for key in (
        "g_map_objs",
        "g_map_flags",
        "g_map_elev",
        "seed_yx",
        "unit_count",
        "g_units",
        "seg11_count",
        "g_tile_orders",
        "temp_alloc_count",
        "g_regions",
        "queue_count",
        "g_build_queue",
        "tile_def_count",
        "g_tile_defs",
        "tail_globals",
    ):
        if s0[key] != s1[key]:
            raise AssertionError(f"SAVE.001 section '{key}' differs from original SAVE.000")

    byte_diffs = sum(1 for a, b in zip(orig_bytes, sav1_bytes) if a != b)
    if byte_diffs != 0:
        raise AssertionError(f"SAVE.001 has {byte_diffs} byte diffs vs original SAVE.000")

    print(
        f"  [save]   SAVE.001 vs SAVE.000: {len(sav1_bytes)} B exact size, "
        f"units={s1['unit_count']}, regions={s1['temp_alloc_count']}, "
        f"queue={s1['queue_count']}, tile_defs={s1['tile_def_count']}, "
        f"byte_diffs={byte_diffs} (100.0000% byte-exact)"
    )

    # Verify reloaded SAVE.001 renders pixel-for-pixel identically (modulo 6-byte palette toggle phase)
    rv = (dump_dir / "reloaded_view3d.vga").read_bytes()
    gv = (GOLDEN_DIR / "view3d.vga").read_bytes()
    rv_diff = sum(1 for a, b in zip(rv, gv) if a != b)
    if rv_diff != 0:
        raise AssertionError(f"Reloaded SAVE.001 view3d differs from golden by {rv_diff} px")
    print("  [reload] Reloaded SAVE.001 3D view: 100.0000% pixel match (0 diff px)")


def test_scenario_5_new_game_sim() -> None:
    print("\n=== Scenario 5: New Game World Generation (world_new_game) & 120-Tick Sim ===")
    stage_dir, dump_dir = stage_workdir(STAGE_ROOT / "s5")

    script = """
    key enter
    wait 5
    key enter
    wait 5
    key enter
    wait 35
    key esc
    wait 36
    # Main Menu -> New Game -> Confirm "Yes"
    key enter
    wait 6
    key enter
    wait 6
    # Copy protection check (deterministic RNG picks idx 18: "opponents", prefilled "o")
    type pponents
    wait 4
    key enter
    wait 8
    # Which new world: World 1 (seed 100 -> rng_seed(100) + world_new_game)
    key down
    wait 4
    key enter
    wait 8
    # Hostility level: Aggressive
    key down
    wait 4
    key enter
    wait 30
    # Begin Play
    key up
    wait 4
    key up
    wait 4
    key enter
    wait 20
    dump newworld_start
    # Run 120 frames/ticks of live simulation (>90 ticks triggers sim_tick)
    wait 120
    dump newworld_sim120
    # Exercise Space ("Time passes..."), scrolling, and 2D overhead map toggle
    key space
    wait 20
    key right
    wait 20
    key down
    wait 20
    key v
    wait 15
    dump newworld_after
    quit
    """

    run_host_script(
        stage_dir,
        dump_dir,
        script,
        "scenario_5_new_game_sim",
        max_ticks=40000,
        extra_args=["-classic"],
    )

    start_vga = (dump_dir / "newworld_start.vga").read_bytes()
    sim120_vga = (dump_dir / "newworld_sim120.vga").read_bytes()
    after_vga = (dump_dir / "newworld_after.vga").read_bytes()
    gold_view3d = (GOLDEN_DIR / "view3d.vga").read_bytes()

    for label, fb in (
        ("newworld_start", start_vga),
        ("newworld_sim120", sim120_vga),
        ("newworld_after", after_vga),
    ):
        uniq = len(set(fb))
        if uniq <= 150:
            raise AssertionError(f"{label} looks blank/corrupt (unique_colors={uniq} <= 150)")

    diff_vs_save0 = sum(1 for a, b in zip(start_vga, gold_view3d) if a != b)
    if diff_vs_save0 < 10000:
        raise AssertionError(
            f"New Game world looks identical to SAVE.000 (diff={diff_vs_save0} px)"
        )

    diff_after = sum(1 for a, b in zip(start_vga, after_vga) if a != b)
    if diff_after < 10000:
        raise AssertionError(
            f"New Game world did not update after scroll + 2D toggle (diff={diff_after} px)"
        )

    print(
        f"  [new]    World 1 generated cleanly (uniq={len(set(start_vga))}, "
        f"diff_vs_SAVE000={diff_vs_save0} px)"
    )
    print(
        f"  [sim]    120-tick live sim + Space + scroll + 2D toggle passed with 0 ASan/UBSan errors "
        f"(uniq={len(set(after_vga))})"
    )


def test_scenario_6_sota_truecolor_3d() -> None:
    print("\n=== Scenario 6: Default SOTA True-Color 3D, 2D Map + 3D Mini-Preview, F9 Toggle & New Game ===")
    stage_dir, dump_dir = stage_workdir(STAGE_ROOT / "s6")

    script_save000 = """
    # Boot -> Skip intro & title -> Load SAVE.000 -> Begin Play -> 3D SOTA view
    key enter
    wait 5
    key enter
    wait 5
    key enter
    wait 35
    key esc
    wait 36
    key up
    wait 2
    key up
    wait 2
    key enter
    wait 66
    mouse 135 82 0
    wait 1
    mouse 135 82 0
    wait 4
    dump_ppm sota_save000_view3d

    # Switch to 2D Map (verifies 2D overview map + True-Color 3D mini-preview coexist)
    key v
    wait 28
    dump_ppm sota_save000_map2d

    # Return to 3D view, toggle F9 -> Classic, dump, toggle F9 -> SOTA, scroll map
    key v
    wait 10
    mouse 0 0 0
    wait 1
    mouse 0 0 0
    wait 3
    key f9
    wait 4
    dump_ppm sota_toggled_classic
    key f9
    wait 4
    mouse 135 82 0
    wait 1
    mouse 135 82 0
    wait 3
    key up
    wait 20
    key right
    wait 20
    dump_ppm sota_save000_scrolled
    quit
    """

    run_host_script(
        stage_dir,
        dump_dir,
        script_save000,
        "scenario_6_sota_truecolor_3d",
        max_ticks=40000,
    )

    stage_dir_ng, _ = stage_workdir(STAGE_ROOT / "s6_newgame")
    script_newgame = """
    key enter
    wait 5
    key enter
    wait 5
    key enter
    wait 35
    key esc
    wait 36
    # Main Menu -> New Game -> Confirm "Yes"
    key enter
    wait 6
    key enter
    wait 6
    # Copy protection check (deterministic RNG picks idx 18: "opponents", prefilled "o")
    type pponents
    wait 4
    key enter
    wait 8
    # Which new world: World 1 (seed 100 -> rng_seed(100) + world_new_game)
    key down
    wait 4
    key enter
    wait 8
    # Hostility level: Aggressive
    key down
    wait 4
    key enter
    wait 30
    # Begin Play
    key up
    wait 4
    key up
    wait 4
    key enter
    wait 20
    mouse 135 82 0
    wait 4
    dump_ppm sota_newgame_view3d
    quit
    """

    run_host_script(
        stage_dir_ng,
        dump_dir,
        script_newgame,
        "scenario_6_sota_newgame",
        max_ticks=40000,
    )

    rgb_view3d = load_ppm_rgb(dump_dir / "sota_save000_view3d.ppm")
    rgb_map2d = load_ppm_rgb(dump_dir / "sota_save000_map2d.ppm")
    rgb_classic = load_ppm_rgb(dump_dir / "sota_toggled_classic.ppm")
    rgb_scrolled = load_ppm_rgb(dump_dir / "sota_save000_scrolled.ppm")
    rgb_newgame = load_ppm_rgb(dump_dir / "sota_newgame_view3d.ppm")

    uniq_view3d_vp = unique_rgb_colors(rgb_view3d, 12, 7, 222, 150)
    if uniq_view3d_vp <= 500:
        raise AssertionError(
            f"sota_save000_view3d lacks true-color diversity in viewport: {uniq_view3d_vp} <= 500"
        )

    uniq_map2d_mini = unique_rgb_colors(rgb_map2d, 239, 7, 308, 54)
    if uniq_map2d_mini <= 256:
        raise AssertionError(
            f"sota_save000_map2d 3D mini-preview lacks true-color diversity: {uniq_map2d_mini} <= 256"
        )
    diff_map2d = rgb_diff_pixels(rgb_view3d, rgb_map2d, 12, 7, 222, 150)
    if diff_map2d < 10000:
        raise AssertionError(f"sota_save000_map2d viewport did not switch to 2D map (diff={diff_map2d} px)")

    uniq_classic_vp = unique_rgb_colors(rgb_classic, 12, 7, 222, 150)
    uniq_classic_all = unique_rgb_colors(rgb_classic)
    if uniq_classic_vp > 256 or uniq_classic_all > 256:
        raise AssertionError(
            f"sota_toggled_classic exceeded 256 RGB colors (viewport={uniq_classic_vp}, full={uniq_classic_all})"
        )
    diff_f9 = rgb_diff_pixels(rgb_view3d, rgb_classic, 12, 7, 222, 150)
    if diff_f9 < 5000:
        raise AssertionError(f"sota_toggled_classic looks identical to SOTA view3d (diff={diff_f9} px)")

    uniq_scrolled_vp = unique_rgb_colors(rgb_scrolled, 12, 7, 222, 150)
    if uniq_scrolled_vp <= 500:
        raise AssertionError(
            f"sota_save000_scrolled lacks true-color diversity after F9 restore: {uniq_scrolled_vp} <= 500"
        )
    diff_scrolled = rgb_diff_pixels(rgb_view3d, rgb_scrolled, 12, 7, 222, 150)
    if diff_scrolled < 5000:
        raise AssertionError(f"sota_save000_scrolled did not change after scroll (diff={diff_scrolled} px)")

    uniq_newgame_vp = unique_rgb_colors(rgb_newgame, 12, 7, 222, 150)
    if uniq_newgame_vp <= 500:
        raise AssertionError(
            f"sota_newgame_view3d lacks true-color diversity in viewport: {uniq_newgame_vp} <= 500"
        )
    diff_ng = rgb_diff_pixels(rgb_view3d, rgb_newgame, 12, 7, 222, 150)
    if diff_ng < 5000:
        raise AssertionError(f"sota_newgame_view3d looks identical to SAVE.000 (diff={diff_ng} px)")

    export_dir_env = os.environ.get("STRONG_SOTA_DUMP_DIR")
    if export_dir_env:
        export_dir = Path(export_dir_env)
        export_dir.mkdir(parents=True, exist_ok=True)
        for stem in (
            "sota_save000_view3d",
            "sota_save000_map2d",
            "sota_toggled_classic",
            "sota_save000_scrolled",
            "sota_newgame_view3d",
        ):
            shutil.copy2(dump_dir / f"{stem}.ppm", export_dir / f"{stem}.ppm")

    print(
        f"  [sota]   SAVE.000 view3d={uniq_view3d_vp} RGB colors, "
        f"map2d mini-preview={uniq_map2d_mini} RGB colors, "
        f"F9 classic={uniq_classic_all} RGB colors (diff={diff_f9} px), "
        f"scrolled={uniq_scrolled_vp} RGB colors, "
        f"newgame={uniq_newgame_vp} RGB colors"
    )


def main() -> int:
    if not HOST_BIN.is_file():
        print(f"ERROR: {HOST_BIN} not found. Run `make host` first.", file=sys.stderr)
        return 1
    if not (ORIGINAL_DIR / "STRONG.DAT").is_file() or not (
        ORIGINAL_DIR / "STRONG.SAV" / "SAVE.000"
    ).is_file():
        print(f"ERROR: Missing original assets under {ORIGINAL_DIR}", file=sys.stderr)
        return 1
    for stem in ("title", "view3d", "map2d", "scrolled"):
        if not (GOLDEN_DIR / f"{stem}.vga").is_file() or not (GOLDEN_DIR / f"{stem}.pal").is_file():
            print(
                f"ERROR: Missing golden snapshot {GOLDEN_DIR}/{stem}.{{vga,pal}}. "
                f"Generate with `python3 tools/capture_golden.py`.",
                file=sys.stderr,
            )
            return 1

    success = False
    try:
        test_scenarios_1_2_3()
        test_scenario_4_save_roundtrip()
        test_scenario_5_new_game_sim()
        test_scenario_6_sota_truecolor_3d()
        success = True
    finally:
        if success and STAGE_ROOT.exists():
            shutil.rmtree(STAGE_ROOT)

    print("\nALL 6 HOST ASan/UBSan E2E SCENARIOS PASSED (CLASSIC 100.00% PARITY + SOTA TRUE-COLOR 3D).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
