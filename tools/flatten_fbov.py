#!/usr/bin/env python3
"""
Flatten Borland C++ VROOMM (FBOV) overlays in STRONG.EXE into a single standard
un-overlaid 16-bit MZ executable for seamless analysis in Ghidra and radare2.

What this does:
  1. Preserves the resident MZ image (paragraphs 0x0000..0x1D62) and all 1,832
     original MZ relocations.
  2. Appends all 51 FBOV overlay code segments cleanly at paragraph-aligned
     offsets starting at paragraph 0x1E00.
  3. Resolves all 13,367 Borland overlay relocations (seg_index * 8 -> real
     resident segment paragraph) and adds them to the MZ relocation table.
  4. Rewrites every 5-byte `INT 3Fh` thunk (`CD 3F off_lo off_hi 00`) in the
     resident stub segments (0x12A6..0x140D) into a 5-byte `JMP FAR seg:off`
     (`EA off_lo off_hi seg_lo seg_hi`) pointing directly into the flattened
     overlay segment, with an MZ relocation entry on the segment word.
  5. Writes `docs/flat_map.json` describing every segment, overlay, and thunk
     for automated labeling/disassembly in Ghidra.

Usage:
    python3 tools/flatten_fbov.py original/STRONG.EXE docs/segment_map.json extracted/STRONG_FLAT.EXE --map docs/flat_map.json
"""

import argparse
import json
import struct
from pathlib import Path


def flatten_fbov(exe_path: Path, seg_map_path: Path, out_exe: Path, out_map: Path | None) -> None:
    exe = exe_path.read_bytes()
    smap = json.loads(seg_map_path.read_text())
    mz = smap["mz"]
    segs = smap["segments"]
    overlays = smap["overlays"]

    hdr_size = mz["hdr_size"]
    mz_size = mz["mz_size"]
    lfarlc = mz["lfarlc"]
    crlc = mz["crlc"]

    # 1. Start with resident image and original relocations
    resident = bytearray(exe[hdr_size:mz_size])
    relocs: list[tuple[int, int]] = [
        struct.unpack_from("<HH", exe, lfarlc + i * 4)
        for i in range(crlc)
    ]

    # Pad resident image cleanly to paragraph 0x1E00 (122,880 bytes)
    ovr_base_para = 0x1E00
    ovr_base_byte = ovr_base_para * 16
    if len(resident) > ovr_base_byte:
        raise ValueError(f"Resident image {len(resident):#x} exceeds overlay base {ovr_base_byte:#x}")
    flat_img = bytearray(resident) + bytearray(ovr_base_byte - len(resident))

    cur_para = ovr_base_para
    flat_overlays = []
    rewritten_thunks = 0
    resolved_ovr_relocs = 0

    # 2. Append all 51 overlays & resolve their relocations
    for ovr in overlays:
        oid = ovr["overlay_id"]
        code_size = ovr["code_size"]
        reloc_size = ovr["reloc_size"]
        file_off = ovr["file_offset"]
        stub_seg = ovr["stub_seg"]

        if code_size == 0:
            flat_overlays.append(
                {
                    "overlay_id": oid,
                    "seg_index": ovr["seg_index"],
                    "stub_seg": stub_seg,
                    "flat_seg": None,
                    "code_size": 0,
                    "thunks": [],
                }
            )
            continue

        flat_seg = cur_para
        code = bytearray(exe[file_off : file_off + code_size])
        rel_bytes = exe[file_off + code_size : file_off + code_size + reloc_size]

        # Apply overlay relocations: each uint16 offset points to a word = seg_index * 8
        for i in range(0, len(rel_bytes), 2):
            r_off = struct.unpack_from("<H", rel_bytes, i)[0]
            word = struct.unpack_from("<H", code, r_off)[0]
            if word % 8 != 0:
                raise ValueError(f"ovr[{oid}] reloc +{r_off:#x}: word {word:#x} not divisible by 8")
            seg_idx = word // 8
            if seg_idx >= len(segs):
                raise ValueError(f"ovr[{oid}] reloc +{r_off:#x}: seg_idx {seg_idx} out of range")
            target_para = segs[seg_idx]["seg"]
            struct.pack_into("<H", code, r_off, target_para)
            relocs.append((r_off, flat_seg))
            resolved_ovr_relocs += 1

        # Append paragraph-padded overlay code
        padded_len = (code_size + 15) & ~15
        flat_img.extend(code)
        flat_img.extend(b"\x00" * (padded_len - code_size))
        cur_para += padded_len // 16

        # 3. Rewrite all 5-byte INT 3Fh thunks in stub_seg to JMP FAR flat_seg:target_off
        flat_thunks = []
        for t in ovr["thunks"]:
            stub_off = t["stub_off"]
            target_off = t["target_off"]
            img_off = stub_seg * 16 + stub_off
            orig = bytes(flat_img[img_off : img_off + 5])
            expected = b"\xcd\x3f" + struct.pack("<H", target_off) + b"\x00"
            if orig != expected:
                raise ValueError(
                    f"ovr[{oid}] thunk {t['index']} @ {stub_seg:04x}:{stub_off:04x}: "
                    f"expected {expected.hex()}, got {orig.hex()}"
                )
            # EA <off_lo> <off_hi> <seg_lo> <seg_hi>
            flat_img[img_off : img_off + 5] = b"\xea" + struct.pack("<HH", target_off, flat_seg)
            relocs.append((stub_off + 3, stub_seg))
            rewritten_thunks += 1
            flat_thunks.append(
                {
                    "index": t["index"],
                    "stub_seg": stub_seg,
                    "stub_off": stub_off,
                    "target_seg": flat_seg,
                    "target_off": target_off,
                }
            )

        flat_overlays.append(
            {
                "overlay_id": oid,
                "seg_index": ovr["seg_index"],
                "stub_seg": stub_seg,
                "flat_seg": flat_seg,
                "code_size": code_size,
                "thunks": flat_thunks,
            }
        )

    # 4. Build standard MZ executable header
    new_lfarlc = 0x40
    reloc_table = bytearray()
    for off, seg in relocs:
        reloc_table.extend(struct.pack("<HH", off, seg))

    new_hdr_size = (new_lfarlc + len(reloc_table) + 15) & ~15
    new_cparhdr = new_hdr_size // 16
    total_size = new_hdr_size + len(flat_img)
    new_cblp = total_size % 512
    new_cp = (total_size + 511) // 512

    mz_hdr = bytearray(new_hdr_size)
    struct.pack_into(
        "<2s13H",
        mz_hdr,
        0,
        b"MZ",
        new_cblp,
        new_cp,
        len(relocs),
        new_cparhdr,
        mz["minalloc"],
        mz["maxalloc"],
        mz["ss"],
        mz["sp"],
        0,  # checksum
        mz["ip"],
        mz["cs"],
        new_lfarlc,
        0,  # ovno
    )
    mz_hdr[new_lfarlc : new_lfarlc + len(reloc_table)] = reloc_table

    out_exe.parent.mkdir(parents=True, exist_ok=True)
    out_exe.write_bytes(mz_hdr + flat_img)

    print(f"Wrote flattened MZ executable: {out_exe} ({total_size} bytes)")
    print(f"  Flat image size: {len(flat_img)} bytes (ends at paragraph {cur_para:#06x})")
    print(f"  Total relocations: {len(relocs)} (resident={crlc}, overlay={resolved_ovr_relocs}, thunk={rewritten_thunks})")

    if out_map:
        out_map.parent.mkdir(parents=True, exist_ok=True)
        flat_meta = {
            "source_sha256": smap["sha256"],
            "flat_image_end_para": cur_para,
            "total_relocs": len(relocs),
            "resident_code_segments": [
                {"seg_index": s["index"], "seg": s["seg"], "size": s["size"]}
                for s in segs
                if s["flags"] == 1 and s["size"] > 0
            ],
            "data_segments": [
                {"seg_index": s["index"], "seg": s["seg"], "size": s["size"]}
                for s in segs
                if s["flags"] == 0 and s["size"] > 0
            ],
            "overlays": flat_overlays,
        }
        out_map.write_text(json.dumps(flat_meta, indent=2) + "\n")
        print(f"Wrote flat map: {out_map}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Flatten Borland FBOV overlays into a single MZ EXE")
    parser.add_argument("exe", type=Path, help="Path to original STRONG.EXE")
    parser.add_argument("seg_map", type=Path, help="Path to docs/segment_map.json")
    parser.add_argument("out_exe", type=Path, help="Output flattened MZ path (e.g. extracted/STRONG_FLAT.EXE)")
    parser.add_argument("--map", type=Path, default=None, help="Output flat map JSON (e.g. docs/flat_map.json)")
    args = parser.parse_args()
    flatten_fbov(args.exe, args.seg_map, args.out_exe, args.map)


if __name__ == "__main__":
    main()
