#!/usr/bin/env python3
"""
Match Intel OMF object modules inside Borland C++ 3.1 libraries (CL.LIB, OVERLAY.LIB,
C0L.OBJ) against resident code segments of STRONG.EXE using fixup-masked byte patterns.

Outputs docs/crt_symbols.json for automated naming & typing in Ghidra.

Usage:
    python3 tools/match_borland_lib.py original/STRONG.EXE docs/segment_map.json toolchain/bc31/LIB --out docs/crt_symbols.json
"""

import argparse
import json
import struct
from pathlib import Path


def read_idx(buf: bytes, pos: int) -> tuple[int, int]:
    b = buf[pos]
    if b & 0x80:
        return ((b & 0x7F) << 8) | buf[pos + 1], pos + 2
    return b, pos + 1


def parse_omf_modules(data: bytes) -> list[dict]:
    """Parse one or more Intel OMF object modules (.OBJ or .LIB)."""
    modules = []
    pos = 0
    n = len(data)
    page_size = 1

    # Library header record 0xF0
    if pos < n and data[pos] == 0xF0:
        rec_len = struct.unpack_from("<H", data, pos + 1)[0]
        page_size = rec_len + 3
        pos = page_size

    cur = None
    last_ledata = None

    while pos + 3 <= n:
        rec_type = data[pos]
        if rec_type == 0xF1:  # LIBEND
            break
        rec_len = struct.unpack_from("<H", data, pos + 1)[0]
        body_start = pos + 3
        body_end = body_start + rec_len - 1  # exclude checksum byte
        if body_end > n:
            break
        body = data[body_start:body_end]
        next_pos = pos + 3 + rec_len

        if rec_type == 0x80:  # THEADR
            slen = body[0]
            mod_name = body[1 : 1 + slen].decode("ascii", "replace")
            cur = {
                "name": mod_name,
                "lnames": [""],
                "segs": [None],  # 1-based
                "publics": [],   # (seg_idx, offset, name)
                "code": {},      # seg_idx -> bytearray
                "mask": {},      # seg_idx -> bytearray (1=fixed, 0=reloc wildcard)
            }
            last_ledata = None
        elif cur is not None:
            if rec_type == 0x96:  # LNAMES
                p = 0
                while p < len(body):
                    slen = body[p]
                    cur["lnames"].append(body[p + 1 : p + 1 + slen].decode("ascii", "replace"))
                    p += 1 + slen
            elif rec_type == 0x98:  # SEGDEF (16-bit)
                acbp = body[0]
                p = 1
                if (acbp >> 5) == 0:
                    p += 3  # frame + offset
                seg_len = struct.unpack_from("<H", body, p)[0]
                p += 2
                name_idx, p = read_idx(body, p)
                class_idx, p = read_idx(body, p)
                seg_name = cur["lnames"][name_idx] if name_idx < len(cur["lnames"]) else ""
                cls_name = cur["lnames"][class_idx] if class_idx < len(cur["lnames"]) else ""
                cur["segs"].append({"name": seg_name, "class": cls_name, "len": seg_len})
            elif rec_type == 0x90:  # PUBDEF (16-bit)
                p = 0
                grp_idx, p = read_idx(body, p)
                seg_idx, p = read_idx(body, p)
                if seg_idx == 0:
                    p += 2
                while p < len(body):
                    slen = body[p]
                    sym = body[p + 1 : p + 1 + slen].decode("ascii", "replace")
                    p += 1 + slen
                    if p + 2 > len(body):
                        break
                    off = struct.unpack_from("<H", body, p)[0]
                    p += 2
                    _, p = read_idx(body, p)  # type index
                    cur["publics"].append((seg_idx, off, sym))
            elif rec_type == 0xA0:  # LEDATA (16-bit)
                p = 0
                seg_idx, p = read_idx(body, p)
                off = struct.unpack_from("<H", body, p)[0]
                p += 2
                chunk = body[p:]
                buf = cur["code"].setdefault(seg_idx, bytearray())
                msk = cur["mask"].setdefault(seg_idx, bytearray())
                need = off + len(chunk)
                if len(buf) < need:
                    buf.extend(b"\x00" * (need - len(buf)))
                    msk.extend(b"\x00" * (need - len(msk)))
                buf[off:need] = chunk
                msk[off:need] = b"\x01" * len(chunk)
                last_ledata = (seg_idx, off, len(chunk))
            elif rec_type == 0x9C and last_ledata is not None:  # FIXUPP (16-bit)
                seg_idx, base_off, _ = last_ledata
                msk = cur["mask"].get(seg_idx)
                p = 0
                while p < len(body):
                    b0 = body[p]
                    if (b0 & 0x80) == 0:
                        # THREAD subrecord
                        p += 1
                        method = (b0 >> 2) & 7
                        if (b0 & 0x40) == 0:  # target thread
                            if method in (0, 1, 2):
                                _, p = read_idx(body, p)
                        else:  # frame thread
                            if method in (0, 1, 2):
                                _, p = read_idx(body, p)
                    else:
                        # FIXUP subrecord
                        if p + 2 >= len(body):
                            break
                        locat = (b0 << 8) | body[p + 1]
                        p += 2
                        loc = (locat >> 10) & 0xF
                        data_off = locat & 0x3FF
                        fix_data = body[p]
                        p += 1
                        # Frame datum
                        if (fix_data & 0x80) == 0:
                            fmethod = (fix_data >> 4) & 7
                            if fmethod in (0, 1, 2):
                                _, p = read_idx(body, p)
                        # Target datum
                        if (fix_data & 0x08) == 0:
                            _, p = read_idx(body, p)
                        # Target displacement
                        if (fix_data & 0x04) == 0:
                            p += 2
                        # Mask out relocated bytes in LEDATA
                        fix_len = {0: 1, 1: 2, 2: 2, 3: 4, 4: 1, 5: 2}.get(loc, 2)
                        if msk is not None:
                            s = base_off + data_off
                            for k in range(s, min(len(msk), s + fix_len)):
                                msk[k] = 0
            elif rec_type == 0x8A:  # MODEND
                modules.append(cur)
                cur = None
                last_ledata = None
                if page_size > 1:
                    next_pos = ((next_pos + page_size - 1) // page_size) * page_size

        pos = next_pos

    return modules


def match_pattern(haystack: bytes, needle: bytes, mask: bytes, min_ratio: float = 1.0) -> list[int]:
    """Find all offsets in haystack where needle matches at least min_ratio of masked (1) bytes."""
    nlen = len(needle)
    total_fixed = sum(mask)
    if nlen < 10 or total_fixed < 10:
        return []
    # Find longest contiguous unmasked anchor to speed up search
    best_a, best_len = 0, 0
    i = 0
    while i < nlen:
        if mask[i]:
            j = i
            while j < nlen and mask[j]:
                j += 1
            if j - i > best_len:
                best_a, best_len = i, j - i
            i = j
        else:
            i += 1
    if best_len < 4:
        return []

    max_mismatch = int((1.0 - min_ratio) * total_fixed)
    anchor = bytes(needle[best_a : best_a + best_len])
    hits = []
    start = 0
    hlen = len(haystack)
    while True:
        idx = haystack.find(anchor, start)
        if idx == -1:
            break
        cand = idx - best_a
        if 0 <= cand and cand + nlen <= hlen:
            mm = 0
            for k in range(nlen):
                if mask[k] and haystack[cand + k] != needle[k]:
                    mm += 1
                    if mm > max_mismatch:
                        break
            if mm <= max_mismatch:
                hits.append(cand)
        start = idx + 1
    return hits


def main() -> None:
    parser = argparse.ArgumentParser(description="Match Borland C++ 3.1 LIB functions in STRONG.EXE")
    parser.add_argument("exe", type=Path)
    parser.add_argument("seg_map", type=Path)
    parser.add_argument("lib_dir", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()

    exe = args.exe.read_bytes()
    smap = json.loads(args.seg_map.read_text())
    hdr_size = smap["mz"]["hdr_size"]
    segs = smap["segments"]

    # Collect resident code segment slices (seg[0]..seg[4])
    res_slices = []
    for s in segs:
        if s["flags"] == 1 and s["size"] > 0:
            off = hdr_size + s["seg"] * 16
            res_slices.append((s["index"], s["seg"], exe[off : off + s["size"]]))

    lib_files = [
        args.lib_dir / "CL.LIB",
        args.lib_dir / "OVERLAY.LIB",
        args.lib_dir / "C0L.OBJ",
    ]
    all_mods = []
    for lf in lib_files:
        if lf.exists():
            mods = parse_omf_modules(lf.read_bytes())
            print(f"Parsed {len(mods):3d} OMF modules from {lf.name}")
            for m in mods:
                m["lib"] = lf.name
            all_mods.extend(mods)

    matched_symbols = {}  # (rel_seg, off) -> info
    for ratio in (1.0, 0.94):
        for m in all_mods:
            for seg_idx, code_buf in m["code"].items():
                if seg_idx >= len(m["segs"]) or m["segs"][seg_idx] is None:
                    continue
                seg_meta = m["segs"][seg_idx]
                if "CODE" not in seg_meta["class"].upper() and "TEXT" not in seg_meta["name"].upper():
                    continue
                mask_buf = m["mask"][seg_idx]
                fixed_bytes = sum(mask_buf)
                min_fb = 10 if ratio == 1.0 else 20
                if len(code_buf) < 12 or fixed_bytes < min_fb:
                    continue
                pubs = [(off, sym) for s_i, off, sym in m["publics"] if s_i == seg_idx]
                if not pubs:
                    continue

                for res_idx, rel_seg, hay in res_slices:
                    hits = match_pattern(hay, code_buf, mask_buf, min_ratio=ratio)
                    if len(hits) == 1:
                        base_off = hits[0]
                        for p_off, sym in pubs:
                            key = (rel_seg, base_off + p_off)
                            if key not in matched_symbols:
                                matched_symbols[key] = {
                                    "rel_seg": rel_seg,
                                    "offset": base_off + p_off,
                                    "name": sym,
                                    "module": m["name"],
                                    "lib": m["lib"],
                                    "code_len": len(code_buf),
                                    "fixed_bytes": fixed_bytes,
                                    "exact": ratio == 1.0,
                                }

    results = sorted(matched_symbols.values(), key=lambda x: (x["rel_seg"], x["offset"]))
    print(f"\nMatched {len(results)} unique Borland CRT symbols in resident code:")
    for r in results:
        print(
            f"  {r['rel_seg']:04x}:{r['offset']:04x}  {r['name']:24s}  "
            f"({r['lib']}:{r['module']}, {r['fixed_bytes']}/{r['code_len']} bytes)"
        )

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(results, indent=2) + "\n")
    print(f"\nWrote {len(results)} CRT symbols to {args.out}")


if __name__ == "__main__":
    main()
