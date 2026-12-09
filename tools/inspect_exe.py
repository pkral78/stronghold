#!/usr/bin/env python3
"""
Inspect and extract Borland C++ MZ + VROOMM (FBOV) overlays from STRONG.EXE.

Usage:
    python3 tools/inspect_exe.py original/STRONG.EXE
    python3 tools/inspect_exe.py original/STRONG.EXE --json docs/segment_map.json
    python3 tools/inspect_exe.py original/STRONG.EXE --extract extracted/exe
"""

import argparse
import hashlib
import json
import struct
from pathlib import Path


def parse_exe(path: Path) -> dict:
    data = path.read_bytes()
    if data[:2] != b"MZ":
        raise ValueError(f"{path} is not an MZ executable")

    (
        _magic,
        cblp,
        cp,
        crlc,
        cparhdr,
        minalloc,
        maxalloc,
        ss,
        sp,
        csum,
        ip,
        cs,
        lfarlc,
        ovno,
    ) = struct.unpack_from("<14H", data, 0)

    hdr_size = cparhdr * 16
    mz_size = (cp - 1) * 512 + (cblp if cblp else 512)
    relocs = [
        struct.unpack_from("<HH", data, lfarlc + i * 4)
        for i in range(crlc)
    ]

    info = {
        "file": path.name,
        "size": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "mz": {
            "cblp": cblp,
            "cp": cp,
            "crlc": crlc,
            "cparhdr": cparhdr,
            "hdr_size": hdr_size,
            "mz_size": mz_size,
            "resident_image_size": mz_size - hdr_size,
            "minalloc": minalloc,
            "maxalloc": maxalloc,
            "ss": ss,
            "sp": sp,
            "cs": cs,
            "ip": ip,
            "lfarlc": lfarlc,
            "ovno": ovno,
            "tlink_header_bytes": data[0x1C:0x24].hex(),
        },
        "fbov": None,
        "segments": [],
        "overlays": [],
    }

    if len(data) > mz_size and data[mz_size : mz_size + 4] == b"FBOV":
        fbov_magic, ovr_size, seg_off, seg_cnt = struct.unpack_from(
            "<4sIII", data, mz_size
        )
        fbov_data_start = mz_size + 16
        info["fbov"] = {
            "magic": fbov_magic.decode("ascii"),
            "file_offset": mz_size,
            "data_start": fbov_data_start,
            "ovr_size": ovr_size,
            "seg_table_file_offset": seg_off,
            "seg_count": seg_cnt,
        }

        for idx in range(seg_cnt):
            seg, size, flags, extra = struct.unpack_from(
                "<4H", data, seg_off + idx * 8
            )
            kind = {
                0: "data_or_bss",
                1: "resident_code",
                3: "overlay_stub",
                4: "special_or_far",
            }.get(flags, f"unknown_{flags}")

            seg_entry = {
                "index": idx,
                "seg": seg,
                "size": size,
                "flags": flags,
                "extra": extra,
                "kind": kind,
            }
            info["segments"].append(seg_entry)

            if flags == 3:
                stub_file_off = hdr_size + seg * 16
                int3f, mem_seg, ovr_rel_off, code_size, reloc_size, n_entries = (
                    struct.unpack_from("<HHIHHH", data, stub_file_off)
                )
                thunks = []
                p = stub_file_off + 32
                end = stub_file_off + size
                thunk_idx = 0
                while p + 5 <= end and data[p : p + 2] == b"\xcd\x3f":
                    target_off = struct.unpack_from("<H", data, p + 2)[0]
                    thunks.append(
                        {
                            "index": thunk_idx,
                            "stub_seg": seg,
                            "stub_off": 32 + thunk_idx * 5,
                            "target_off": target_off,
                        }
                    )
                    p += 5
                    thunk_idx += 1

                ovr_file_off = fbov_data_start + ovr_rel_off
                reloc_file_off = ovr_file_off + code_size
                ovr_relocs = []
                if reloc_size >= 2:
                    for r_off in range(0, reloc_size, 2):
                        ovr_relocs.append(
                            struct.unpack_from("<H", data, reloc_file_off + r_off)[0]
                        )

                info["overlays"].append(
                    {
                        "overlay_id": len(info["overlays"]),
                        "seg_index": idx,
                        "stub_seg": seg,
                        "stub_size": size,
                        "ovr_rel_off": ovr_rel_off,
                        "file_offset": ovr_file_off,
                        "code_size": code_size,
                        "reloc_size": reloc_size,
                        "reloc_count": len(ovr_relocs),
                        "thunk_count": len(thunks),
                        "thunks": thunks,
                    }
                )

    info["reloc_count"] = len(relocs)
    return info


def extract_segments(exe_path: Path, info: dict, out_dir: Path) -> None:
    data = exe_path.read_bytes()
    out_dir.mkdir(parents=True, exist_ok=True)
    hdr_size = info["mz"]["hdr_size"]
    mz_size = info["mz"]["mz_size"]

    (out_dir / "resident_image.bin").write_bytes(data[hdr_size:mz_size])

    ovr_dir = out_dir / "overlays"
    ovr_dir.mkdir(exist_ok=True)
    for ovr in info["overlays"]:
        oid = ovr["overlay_id"]
        start = ovr["file_offset"]
        code_end = start + ovr["code_size"]
        reloc_end = code_end + ovr["reloc_size"]
        (ovr_dir / f"ovr_{oid:02d}_seg{ovr['seg_index']:02d}_stub{ovr['stub_seg']:04x}.bin").write_bytes(
            data[start:code_end]
        )
        if ovr["reloc_size"] > 0:
            (ovr_dir / f"ovr_{oid:02d}_seg{ovr['seg_index']:02d}_stub{ovr['stub_seg']:04x}.reloc").write_bytes(
                data[code_end:reloc_end]
            )


def print_summary(info: dict) -> None:
    mz = info["mz"]
    print(f"File: {info['file']} ({info['size']} bytes)")
    print(f"SHA256: {info['sha256']}")
    print(
        f"MZ: hdr={mz['hdr_size']:#x} image={mz['resident_image_size']} bytes "
        f"relocs={mz['crlc']} CS:IP={mz['cs']:04x}:{mz['ip']:04x} SS:SP={mz['ss']:04x}:{mz['sp']:04x}"
    )
    if info["fbov"]:
        fb = info["fbov"]
        print(
            f"FBOV: offset={fb['file_offset']:#x} ovr_size={fb['ovr_size']} bytes "
            f"segments={fb['seg_count']} overlays={len(info['overlays'])}"
        )
        tot_code = sum(o["code_size"] for o in info["overlays"])
        tot_reloc = sum(o["reloc_size"] for o in info["overlays"])
        tot_thunks = sum(o["thunk_count"] for o in info["overlays"])
        res_code = sum(s["size"] for s in info["segments"] if s["flags"] == 1)
        print(f"Code summary: resident={res_code} bytes, overlays={tot_code} bytes, total={res_code + tot_code} bytes")
        print(f"Overlay relocs: {tot_reloc} bytes, INT 3Fh thunks: {tot_thunks}")
        print("\nResident code segments (flags == 1):")
        for s in info["segments"]:
            if s["flags"] == 1:
                print(f"  seg[{s['index']:2d}] {s['seg']:04x}:0000  size={s['size']:5d} ({s['size']:#06x})")
        print("\nOverlay segments (flags == 3):")
        for o in info["overlays"]:
            print(
                f"  ovr[{o['overlay_id']:2d}] seg[{o['seg_index']:2d}] stub={o['stub_seg']:04x} "
                f"file_off={o['file_offset']:06x} code={o['code_size']:5d} ({o['code_size']:#06x}) "
                f"relocs={o['reloc_count']:4d} thunks={o['thunk_count']:2d}"
            )


def main() -> None:
    parser = argparse.ArgumentParser(description="Inspect Borland C++ FBOV STRONG.EXE")
    parser.add_argument("exe", type=Path, help="Path to STRONG.EXE")
    parser.add_argument("--json", type=Path, help="Write full JSON segment map to path")
    parser.add_argument("--extract", type=Path, help="Extract resident image and overlays to directory")
    args = parser.parse_args()

    info = parse_exe(args.exe)
    print_summary(info)

    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(info, indent=2) + "\n")
        print(f"\nWrote segment map to {args.json}")

    if args.extract:
        extract_segments(args.exe, info, args.extract)
        print(f"Extracted resident image and {len(info['overlays'])} overlays to {args.extract}")


if __name__ == "__main__":
    main()
