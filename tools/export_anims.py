#!/usr/bin/env python3
"""
Export Wave-1 & Wave-2 2x2 1024x1024 pixel-art masters (assets/anims/src/ANMxx_*.png)
into 4-frame horizontal 32-bit RLE BGRA TGA sprite strips (assets/anims/ANMxx.TGA)
for Stronghold Enhanced Combat (all 42 units, 55 abilities).

Usage:
  python3 tools/export_anims.py                       # Export all available masters
  python3 tools/export_anims.py --only 1-17           # Export IDs 1..17
  python3 tools/export_anims.py --only 1,5,23 --contact-sheet /tmp/sheet.png
"""

from __future__ import annotations

import argparse
import glob
import os
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

REPO_ROOT = Path(__file__).resolve().parent.parent
SRC_DIR = REPO_ROOT / "assets" / "anims" / "src"
OUT_DIR = REPO_ROOT / "assets" / "anims"

# (id, slug, ref_tag, target_body_h, cell_w, cell_h)
ANIM_MANIFEST: list[tuple[int, str, str, int, int, int]] = [
    # --- Player Classes (1..17) ---
    ( 1, "fighter_shield_charge",   "fighter_t2",  20, 40, 32),
    ( 2, "fighter_whirlwind",       "fighter_t3",  20, 44, 32),
    ( 3, "mage_frost_nova",         "mage_t2",     20, 44, 32),
    ( 4, "mage_arcane_blink",       "mage_t3",     20, 40, 32),
    ( 5, "cleric_radiant_smite",    "cleric_t2",   24, 40, 32),
    ( 6, "cleric_sanctuary_ward",   "cleric_t3",   19, 44, 32),
    ( 7, "thief_nimble_evade",      "thief_t1",    17, 40, 32),
    ( 8, "thief_smoke_step",        "thief_t2",    17, 40, 32),
    ( 9, "thief_venom_blade",       "thief_t3",    17, 40, 32),
    (10, "archer_split_volley",     "archer_t2",   19, 40, 32),
    (11, "archer_pinning_shot",     "archer_t3",   19, 40, 32),
    (12, "elf_acrobatic_vault",     "elf_t2",      19, 44, 32),
    (13, "elf_starfall_barrage",    "elf_t2",      19, 44, 32),
    (14, "dwarf_shield_brace",      "dwarf_t2",    18, 40, 32),
    (15, "dwarf_hammer_shockwave",  "dwarf_t2",    19, 44, 32),
    (16, "halfling_tumble_dodge",   "halfling_t1", 13, 36, 28),
    (17, "halfling_dazzling_stone", "halfling_t2", 16, 36, 28),
    # --- Iconic Enemies (18..27) ---
    (18, "goblin_scamper_leap",     "goblin",      16, 40, 32),
    (19, "orc_berserk_rush",        "orc",         17, 40, 32),
    (20, "skeleton_bone_reassemble","skeleton",    20, 40, 32),
    (21, "minotaur_bull_charge",    "minotaur",    20, 48, 36),
    (22, "troll_boulder_slam",      "troll",       23, 48, 36),
    (23, "vampire_bat_swarm",       "vampire",     21, 40, 32),
    (24, "red_dragon_wing_gust",    "red_dragon",  27, 64, 44),
    (25, "red_dragon_swoop_inferno","red_dragon",  27, 64, 44),
    (26, "mindark_dark_rift",       "mindark",     19, 44, 32),
    (27, "mindark_void_nova",       "mindark",     19, 44, 32),
    # --- Wave-2 Evil Counterparts & Raiders (28..33) ---
    (28, "evil_fighter_pike_impale",  "evil_fighter",    19, 44, 32),
    (29, "kobold_caltrop_toss",       "kobold",          14, 40, 32),
    (30, "hobgoblin_phalanx_march",   "hobgoblin",       17, 44, 32),
    (31, "evil_mage_shadow_bolt",     "evil_mage",       19, 44, 32),
    (32, "evil_cleric_unholy_blight", "evil_cleric",     19, 44, 32),
    (33, "evil_thief_shadow_ambush",  "evil_thief",      17, 40, 32),
    # --- Wave-2 Beasts, Flyers & Crawlers (34..43) ---
    (34, "carrion_crawler_tentacle_lash", "carrion_crawler", 13, 44, 32),
    (35, "giant_ant_acid_spit",           "giant_ant",       16, 48, 32),
    (36, "harpy_siren_screech",           "harpy",           26, 48, 36),
    (37, "dire_wolf_pack_pounce",         "dire_wolf",       15, 48, 32),
    (38, "giant_bat_sonic_dive",          "giant_bat",       18, 44, 32),
    (39, "giant_toad_tongue_snatch",      "giant_toad",      16, 48, 32),
    (40, "manscorpion_venom_volley",      "manscorpion",     20, 48, 36),
    (41, "giant_scorpion_stinger_impale", "giant_scorpion",  20, 48, 36),
    (42, "griffon_talon_dive",            "griffon",         28, 64, 44),
    (43, "cockatrice_feather_flurry",     "cockatrice",      26, 56, 40),
    # --- Wave-2 High-Tier Monsters, Constructs, Giants & Apex Bosses (44..55) ---
    (44, "blast_spore_spore_burst",       "blast_spore",     17, 44, 32),
    (45, "obsidian_statue_juggernaut",    "obsidian_statue", 19, 44, 32),
    (46, "wood_golem_root_snare",         "wood_golem",      15, 44, 32),
    (47, "medusa_serpent_volley",         "medusa",          18, 44, 32),
    (48, "wight_soul_chill",              "wight",           18, 44, 32),
    (49, "blue_dragon_storm_buffet",      "blue_dragon",     27, 64, 44),
    (50, "blue_dragon_thunder_swoop",     "blue_dragon",     27, 64, 44),
    (51, "purple_worm_burrow_ambush",     "purple_worm",     23, 48, 36),
    (52, "stone_giant_quake_hurl",        "stone_giant",     28, 48, 40),
    (53, "fire_giant_magma_cleave",       "fire_giant",      28, 48, 40),
    (54, "lesser_phoenix_solar_dive",     "lesser_phoenix",  30, 64, 44),
    (55, "lesser_phoenix_rebirth_flare",  "lesser_phoenix",  30, 64, 44),
]


def parse_only(spec: str | None) -> set[int]:
    if not spec:
        return {row[0] for row in ANIM_MANIFEST}
    out: set[int] = set()
    for part in spec.split(","):
        part = part.strip()
        if not part:
            continue
        if "-" in part:
            lo, hi = part.split("-", 1)
            out.update(range(int(lo), int(hi) + 1))
        else:
            out.add(int(part))
    return out


def find_source_master(aid: int, slug: str) -> Path | None:
    for ext in ("png", "jpg", "jpeg"):
        p = SRC_DIR / f"ANM{aid:02d}_{slug}.{ext}"
        if p.is_file():
            return p
    matches = sorted(SRC_DIR.glob(f"ANM{aid:02d}_*.*"))
    return matches[0] if matches else None


def slice_and_downscale_2x2(
    src_path: Path, target_body_h: int, cell_w: int, cell_h: int
) -> list[Image.Image]:
    im = Image.open(src_path).convert("RGB")
    w, h = im.size
    hw, hh = w // 2, h // 2
    quads = [(0, 0, hw, hh), (hw, 0, w, hh), (0, hh, hw, h), (hw, hh, w, h)]

    # Auto-detect chroma key from top-left corner pixel: green (#00FF00) vs magenta (#FF00FF)
    c0 = np.array(im.crop((0, 0, 8, 8)), dtype=np.int16).mean(axis=(0, 1))
    use_magenta = (c0[0] > 150 and c0[2] > 150 and c0[1] < 100)

    raw_frames = []
    heights = []
    for box in quads:
        q = np.array(im.crop(box), dtype=np.int16)
        r, g, b = q[..., 0], q[..., 1], q[..., 2]
        if use_magenta:
            is_bg = (r > 145) & (b > 145) & (np.minimum(r, b) - g > 50)
        else:
            is_bg = (g > 145) & (g - np.maximum(r, b) > 50)
        ys, xs = np.where(~is_bg)
        if len(xs) == 0:
            raise RuntimeError(f"Empty foreground in quadrant {box} of {src_path}")
        y0, y1 = int(ys.min()), int(ys.max()) + 1
        x0, x1 = int(xs.min()), int(xs.max()) + 1
        raw_frames.append((q, is_bg, x0, y0, x1, y1))
        heights.append(y1 - y0)

    # Use max of frame 0 & frame 3 as unit body height reference so all 4 frames share one scale
    ref_h_px = max(heights[0], heights[3])
    # Also ensure the tallest/widest frame fits safely inside cell_w x (cell_h - 4)
    max_h_px = max(heights)
    max_w_px = max(x1 - x0 for (_, _, x0, _, x1, _) in raw_frames)
    pitch = ref_h_px / float(target_body_h)
    pitch = max(pitch, max_h_px / float(cell_h - 5))
    pitch = max(pitch, max_w_px / float(cell_w - 2))

    frames: list[Image.Image] = []
    for (q, is_bg, x0, y0, x1, y1) in raw_frames:
        nw = max(1, min(cell_w, int(round((x1 - x0) / pitch))))
        nh = max(1, min(cell_h - 4, int(round((y1 - y0) / pitch))))
        rgba = np.zeros((nh, nw, 4), dtype=np.uint8)
        for iy in range(nh):
            sy0 = y0 + int(iy * pitch)
            sy1 = min(q.shape[0], y0 + max(int((iy + 1) * pitch), int(iy * pitch) + 1))
            for ix in range(nw):
                sx0 = x0 + int(ix * pitch)
                sx1 = min(q.shape[1], x0 + max(int((ix + 1) * pitch), int(ix * pitch) + 1))
                cell_bg = is_bg[sy0:sy1, sx0:sx1]
                cy = (sy0 + sy1) // 2
                cx = (sx0 + sx1) // 2
                if is_bg[cy, cx] or cell_bg.mean() > 0.55:
                    continue
                fg_mask = ~cell_bg
                cell_rgb = q[sy0:sy1, sx0:sx1][fg_mask]
                med = np.median(cell_rgb, axis=0)
                rr, gg, bb = int(med[0]), int(med[1]), int(med[2])
                # Chroma-spill suppression on silhouette edges
                if use_magenta:
                    if min(rr, bb) > gg + 55 and rr > 155 and bb > 155 and gg < 95:
                        rr = gg + 18
                        bb = gg + 18
                else:
                    if gg > max(rr, bb) + 55 and gg > 155 and rr < 95 and bb < 95:
                        gg = max(rr, bb) + 12
                rgba[iy, ix] = (rr, gg, bb, 255)
        canvas = Image.new("RGBA", (cell_w, cell_h), (0, 0, 0, 0))
        spr = Image.fromarray(rgba, "RGBA")
        px = (cell_w - nw) // 2
        py = (cell_h - 4) - nh
        canvas.paste(spr, (px, py))
        frames.append(canvas)
    return frames


def write_rle_bgra_tga(path: Path, rgba_img: Image.Image) -> int:
    """Write 32-bit RLE BGRA TGA with top-left origin (compatible with RgbaSprite::load_tga)."""
    w, h = rgba_img.size
    arr = np.array(rgba_img, dtype=np.uint8)
    # Convert RGBA -> BGRA bytes (4 bytes per pixel)
    bgra = np.empty_like(arr)
    bgra[..., 0] = arr[..., 2]
    bgra[..., 1] = arr[..., 1]
    bgra[..., 2] = arr[..., 0]
    bgra[..., 3] = arr[..., 3]
    flat = bgra.reshape(-1, 4)
    n_px = flat.shape[0]

    # RLE encode (image_type = 10, 32-bit, descriptor = 0x28 = top-left + 8-bit alpha)
    out = bytearray()
    out += struct.pack("<BBBHHBHHHHBB", 0, 0, 10, 0, 0, 0, 0, 0, w, h, 32, 0x28)

    i = 0
    while i < n_px:
        row_end = ((i // w) + 1) * w
        # Check for run of identical pixels (max 128, strictly within current scanline)
        run = 1
        p0 = flat[i]
        while i + run < row_end and run < 128 and np.array_equal(flat[i + run], p0):
            run += 1
        if run >= 2:
            out.append(0x80 | (run - 1))
            out.extend(p0.tobytes())
            i += run
        else:
            raw_start = i
            raw_len = 1
            while i + raw_len < row_end and raw_len < 128:
                if i + raw_len + 1 < row_end and np.array_equal(flat[i + raw_len], flat[i + raw_len + 1]):
                    break
                raw_len += 1
            out.append(raw_len - 1)
            out.extend(flat[raw_start : raw_start + raw_len].tobytes())
            i += raw_len

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(out)
    return len(out)


def load_font(sz: int):
    for p in ("/System/Library/Fonts/Menlo.ttc", "/System/Library/Fonts/Helvetica.ttc"):
        if os.path.exists(p):
            try:
                return ImageFont.truetype(p, sz)
            except Exception:
                pass
    return ImageFont.load_default()


def build_contact_sheet(
    rows_exported: list[tuple[int, str, str, list[Image.Image]]],
    out_path: Path,
    ref_dir: Path | None,
) -> None:
    if not rows_exported:
        return
    sc = 4
    # Uniform visual tile size per row
    tile_w = 64 * sc
    tile_h = 44 * sc
    cols = 5  # 1 orig ref + 4 exported frames
    pad = 10
    row_h = tile_h + 26
    W = pad * 2 + cols * tile_w
    H = 44 + len(rows_exported) * row_h + pad
    sheet = Image.new("RGB", (W, H), (20, 22, 28))
    draw = ImageDraw.Draw(sheet)
    f_title = load_font(15)
    f_sub = load_font(12)
    draw.text((pad, 10), f"WAVE-1 PIXEL-ART STRIPS CONTACT SHEET ({len(rows_exported)} abilities, 4x zoom)", fill=(240, 225, 175), font=f_title)

    for ri, (aid, slug, ref_tag, frames) in enumerate(rows_exported):
        ry = 44 + ri * row_h
        draw.text((pad, ry), f"ANM{aid:02d} {slug} ({frames[0].width}x{frames[0].height} x4)", fill=(140, 230, 170), font=f_sub)
        by = ry + 18

        # Column 0: original 1993 ref frame if available in /tmp/w1_refs/
        bx0 = pad
        draw.rectangle([bx0, by, bx0 + tile_w - 4, by + tile_h - 1], fill=(34, 40, 52), outline=(85, 98, 120))
        if ref_dir is not None:
            ref_p = ref_dir / f"{ref_tag}_0.ppm"
            if ref_p.is_file():
                rim = Image.open(ref_p).convert("RGB")
                rarr = np.array(rim)
                bg = (rarr[..., 0] == 255) & (rarr[..., 1] == 0) & (rarr[..., 2] == 255)
                ys, xs = np.where(~bg)
                if len(xs):
                    cw, ch = frames[0].size
                    # Center original sprite cleanly into cw x ch with bottom anchor
                    crop = rarr[ys.min():ys.max()+1, xs.min():xs.max()+1]
                    cbg = bg[ys.min():ys.max()+1, xs.min():xs.max()+1]
                    rgba = np.zeros((crop.shape[0], crop.shape[1], 4), dtype=np.uint8)
                    rgba[..., :3] = crop
                    rgba[..., 3] = np.where(cbg, 0, 255)
                    ospr = Image.fromarray(rgba, "RGBA")
                    up = ospr.resize((ospr.width * sc, ospr.height * sc), Image.NEAREST)
                    px = bx0 + (tile_w - up.width) // 2
                    py = by + tile_h - 16 - up.height
                    sheet.paste(up, (px, max(by + 2, py)), up)
        draw.text((bx0 + 4, by + 3), "1993 ORIG", fill=(200, 210, 225), font=f_sub)

        for ci, fr in enumerate(frames):
            bx = pad + (ci + 1) * tile_w
            draw.rectangle([bx, by, bx + tile_w - 4, by + tile_h - 1], fill=(30, 44, 38), outline=(90, 165, 115))
            up = fr.resize((fr.width * sc, fr.height * sc), Image.NEAREST)
            px = bx + (tile_w - up.width) // 2
            py = by + tile_h - up.height
            sheet.paste(up, (px, max(by + 2, py)), up)
            draw.text((bx + 4, by + 3), f"F{ci + 1}", fill=(145, 240, 175), font=f_sub)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out_path)
    print(f"Saved contact sheet: {out_path} ({sheet.size[0]}x{sheet.size[1]})")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default=None, help="Comma/range list of IDs, e.g. 1-17 or 1,5,23")
    ap.add_argument("--contact-sheet", default=None, help="Optional PNG path for 4x contact sheet")
    ap.add_argument("--ref-dir", default="/tmp/w1_refs", help="Optional dir with extracted 1993 *_0.ppm refs")
    args = ap.parse_args()

    wanted = parse_only(args.only)
    exported = 0
    total_bytes = 0
    rows_exported = []

    for aid, slug, ref_tag, body_h, cw, ch in ANIM_MANIFEST:
        if aid not in wanted:
            continue
        src = find_source_master(aid, slug)
        if src is None:
            print(f"  [MISS] ANM{aid:02d}_{slug}: no source master in {SRC_DIR}")
            continue
        frames = slice_and_downscale_2x2(src, body_h, cw, ch)
        strip = Image.new("RGBA", (cw * 4, ch), (0, 0, 0, 0))
        for i, fr in enumerate(frames):
            strip.paste(fr, (i * cw, 0))
        dst = OUT_DIR / f"ANM{aid:02d}.TGA"
        sz = write_rle_bgra_tga(dst, strip)
        total_bytes += sz
        exported += 1
        rows_exported.append((aid, slug, ref_tag, frames))
        print(f"  [OK]   ANM{aid:02d}.TGA ({slug:26s}): {cw*4:3d}x{ch:2d} ({sz:5d} B)")

    if args.contact_sheet:
        ref_dir = Path(args.ref_dir) if args.ref_dir and Path(args.ref_dir).is_dir() else None
        build_contact_sheet(rows_exported, Path(args.contact_sheet), ref_dir)

    print(f"Exported {exported}/{len(wanted)} strips ({total_bytes:,} B total).")
    return 0 if exported == len(wanted) else 1


if __name__ == "__main__":
    raise SystemExit(main())
