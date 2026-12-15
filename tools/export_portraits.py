#!/usr/bin/env python3
"""Export high-res creature portrait masters to 115x104 32-bit RLE BGRA TGAs.

Reads assets/portraits/src/<NN>_<name>.png, center-crops to 115:104, downscales
via Lanczos with subtle pixel-art crispness, and writes strict DOS 8.3 TGA files
assets/portraits/PORT<NN>.TGA compatible with RgbaSprite::load_tga() (type 10
RLE 32-bit BGRA, top-down origin, opaque alpha 0xFF).
"""

from __future__ import annotations

import pathlib
import struct
import sys
from PIL import Image, ImageFilter

PORTRAIT_W = 115
PORTRAIT_H = 104

PORTRAIT_MANIFEST: list[tuple[int, str]] = [
    (6,  "skeleton"),
    (12, "carrion_crawler"),
    (13, "giant_ant"),
    (15, "dire_wolf"),
    (16, "giant_bat"),
    (17, "blast_spore"),
    (19, "obsidian_statue"),
    (20, "giant_toad"),
    (24, "giant_scorpion"),
    (25, "wood_golem"),
    (32, "purple_worm"),
    (33, "griffon"),
    (39, "cockatrice"),
]


def crop_and_downscale(im: Image.Image) -> Image.Image:
    rgb = im.convert("RGB")
    sw, sh = rgb.size
    target_ar = PORTRAIT_W / PORTRAIT_H
    cur_ar = sw / sh
    if cur_ar > target_ar:
        nw = int(round(sh * target_ar))
        x0 = (sw - nw) // 2
        cropped = rgb.crop((x0, 0, x0 + nw, sh))
    else:
        nh = int(round(sw / target_ar))
        y0 = (sh - nh) // 2
        cropped = rgb.crop((0, y0, sw, y0 + nh))
    down = cropped.resize((PORTRAIT_W, PORTRAIT_H), Image.Resampling.LANCZOS)
    return down.filter(ImageFilter.UnsharpMask(radius=0.8, percent=70, threshold=2))


def write_tga_rle32(path: pathlib.Path, im: Image.Image) -> None:
    """Write 32-bit BGRA RLE-compressed (type 10), top-down origin TGA."""
    w, h = im.size
    assert w == PORTRAIT_W and h == PORTRAIT_H
    rgba = im.convert("RGBA")
    raw = rgba.tobytes()  # R, G, B, A

    pixels: list[bytes] = []
    for i in range(0, len(raw), 4):
        r, g, b, _ = raw[i], raw[i + 1], raw[i + 2], raw[i + 3]
        pixels.append(bytes((b, g, r, 0xFF)))

    # 18-byte TGA header: type=10 (RLE true-color), bpp=32, desc=0x28 (top-down, 8 alpha bits)
    header = struct.pack(
        "<BBBHHBHHHHBB",
        0,     # id_len
        0,     # color_map_type
        10,    # image_type: RLE true-color
        0, 0, 0,  # color_map spec
        0, 0,  # x_origin, y_origin
        w, h,
        32,    # pixel_depth
        0x28,  # image_descriptor: top-down (bit 5) + 8-bit alpha
    )

    body = bytearray()
    n = len(pixels)
    i = 0
    while i < n:
        # Check for run of identical pixels (min 3 to beat raw packet overhead)
        run_len = 1
        while run_len < 128 and i + run_len < n and pixels[i + run_len] == pixels[i]:
            run_len += 1
        if run_len >= 3:
            body.append(0x80 | (run_len - 1))
            body.extend(pixels[i])
            i += run_len
        else:
            raw_start = i
            raw_len = 0
            while raw_len < 128 and i < n:
                # Stop raw packet if a run of >= 3 identical pixels starts here
                if i + 2 < n and pixels[i] == pixels[i + 1] == pixels[i + 2]:
                    break
                raw_len += 1
                i += 1
            if raw_len == 0:
                raw_len = 1
                i += 1
            body.append(raw_len - 1)
            for k in range(raw_start, raw_start + raw_len):
                body.extend(pixels[k])

    path.write_bytes(header + bytes(body))


def main() -> int:
    repo = pathlib.Path(__file__).resolve().parent.parent
    src_dir = repo / "assets" / "portraits" / "src"
    out_dir = repo / "assets" / "portraits"
    out_dir.mkdir(parents=True, exist_ok=True)

    exported = 0
    total_bytes = 0
    for uid, name in PORTRAIT_MANIFEST:
        src_path = src_dir / f"{uid:02d}_{name}.png"
        if not src_path.exists():
            print(f"[skip] missing {src_path}", file=sys.stderr)
            continue
        im = Image.open(src_path)
        scaled = crop_and_downscale(im)
        tga_path = out_dir / f"PORT{uid:02d}.TGA"
        write_tga_rle32(tga_path, scaled)
        sz = tga_path.stat().st_size
        total_bytes += sz
        exported += 1
        print(f"  [ok] {src_path.name:28s} -> {tga_path.name} ({sz:,} B)")

    print(f"Exported {exported}/{len(PORTRAIT_MANIFEST)} portraits ({total_bytes:,} B total).")
    return 0 if exported == len(PORTRAIT_MANIFEST) else 1


if __name__ == "__main__":
    raise SystemExit(main())
