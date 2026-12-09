#!/usr/bin/env python3
"""
Map STRONG.EXE segments and all 51 VROOMM overlays to game subsystems by analyzing:
  - Referenced DGROUP & far-data string literals
  - Inter-overlay call graph (via overlay relocation table)
  - Data segment contents
  - Borland C++ compiler & runtime fingerprint

Usage:
    python3 tools/map_modules.py original/STRONG.EXE docs/segment_map.json
"""

import json
import struct
import sys
from collections import Counter
from pathlib import Path


def read_cstr(buf: bytes, off: int, min_len: int = 4) -> str | None:
    if off < 0 or off >= len(buf):
        return None
    end = buf.find(b"\x00", off, min(len(buf), off + 160))
    if end == -1 or end - off < min_len:
        return None
    raw = buf[off:end]
    if all(32 <= b < 127 or b in (9, 10, 13) for b in raw):
        return raw.decode("ascii").replace("\n", "\\n").replace("\r", "\\r")
    return None


def extract_all_cstrings(buf: bytes, min_len: int = 6) -> list[tuple[int, str]]:
    out = []
    i = 0
    n = len(buf)
    while i < n:
        if 32 <= buf[i] < 127:
            j = i
            while j < n and (32 <= buf[j] < 127 or buf[j] in (9, 10, 13)):
                j += 1
            if j < n and buf[j] == 0 and j - i >= min_len:
                s = buf[i:j].decode("ascii").replace("\n", "\\n").replace("\r", "\\r")
                out.append((i, s))
            i = j + 1
        else:
            i += 1
    return out


def analyze(exe_path: Path, map_path: Path) -> None:
    exe = exe_path.read_bytes()
    smap = json.loads(map_path.read_text())
    hdr_size = smap["mz"]["hdr_size"]
    segs = smap["segments"]

    # Build lookup for data segment slices
    seg_bytes = {}
    for s in segs:
        if s["flags"] in (0, 1) and s["size"] > 0 and s["size"] != 0xFFFF:
            off = hdr_size + s["seg"] * 16
            seg_bytes[s["index"]] = exe[off : off + s["size"]]

    dgroup = seg_bytes[80]
    stub_to_ovr = {o["seg_index"]: o["overlay_id"] for o in smap["overlays"]}

    print("=== DATA SEGMENTS (flags == 0) ===")
    for s in segs:
        if s["flags"] == 0 and s["size"] > 0:
            buf = seg_bytes.get(s["index"], b"")
            cstrs = extract_all_cstrings(buf, min_len=6)
            sample = " | ".join(repr(x[1][:35]) for x in cstrs[:3])
            print(
                f"  seg[{s['index']:2d}] {s['seg']:04x}:0000  size={s['size']:5d}  "
                f"strs={len(cstrs):4d}  {sample}"
            )

    print("\n=== RESIDENT CODE SEGMENTS (flags == 1) ===")
    for s in segs:
        if s["flags"] == 1 and s["size"] > 0:
            buf = seg_bytes.get(s["index"], b"")
            strs = []
            seen = set()
            for i in range(len(buf) - 3):
                if buf[i] == 0x1E and buf[i + 1] == 0x68:
                    val = struct.unpack_from("<H", buf, i + 2)[0]
                    st = read_cstr(dgroup, val)
                    if st and st not in seen:
                        seen.add(st)
                        strs.append(st)
            sample = " | ".join(repr(x[:35]) for x in strs[:4])
            print(
                f"  seg[{s['index']:2d}] {s['seg']:04x}:0000  size={s['size']:5d}  "
                f"dgroup_strs={len(strs):3d}  {sample}"
            )

    print("\n=== ALL 51 OVERLAY MODULES ===")
    call_in_count = Counter()
    ovr_summaries = []
    for ovr in smap["overlays"]:
        oid = ovr["overlay_id"]
        start = ovr["file_offset"]
        code = exe[start : start + ovr["code_size"]]
        rel_bytes = exe[
            start + ovr["code_size"] : start + ovr["code_size"] + ovr["reloc_size"]
        ]

        # Collect relocations and string references
        strs = []
        seen = set()
        called_ovrs = Counter()
        data_segs_used = Counter()

        # 1) push ds; push imm16 (1e 68 xx yy)
        for i in range(len(code) - 3):
            if code[i] == 0x1E and code[i + 1] == 0x68:
                val = struct.unpack_from("<H", code, i + 2)[0]
                st = read_cstr(dgroup, val)
                if st and st not in seen:
                    seen.add(st)
                    strs.append(st)

        # 2) Check overlay relocations for `push seg_idx*8; push imm16` (68 lo hi 68 off_lo off_hi)
        #    and far calls to other overlays
        for i in range(0, len(rel_bytes), 2):
            r = struct.unpack_from("<H", rel_bytes, i)[0]
            word = struct.unpack_from("<H", code, r)[0]
            seg_idx = word // 8
            if seg_idx in stub_to_ovr:
                target_oid = stub_to_ovr[seg_idx]
                called_ovrs[target_oid] += 1
                call_in_count[target_oid] += 1
            elif segs[seg_idx]["flags"] == 0:
                data_segs_used[seg_idx] += 1
                # Check pattern: 68 <reloc_word> 68 <off16>
                if r >= 1 and code[r - 1] == 0x68 and r + 4 < len(code) and code[r + 2] == 0x68:
                    off16 = struct.unpack_from("<H", code, r + 3)[0]
                    buf = seg_bytes.get(seg_idx, b"")
                    st = read_cstr(buf, off16)
                    if st and st not in seen:
                        seen.add(st)
                        strs.append(st)

        # Check for non-call relocations targeting overlay stub segments
        non_call_ovr_relocs = []
        for i in range(0, len(rel_bytes), 2):
            r = struct.unpack_from("<H", rel_bytes, i)[0]
            word = struct.unpack_from("<H", code, r)[0]
            seg_idx = word // 8
            if seg_idx in stub_to_ovr:
                if not (r >= 3 and code[r - 3] == 0x9A):
                    non_call_ovr_relocs.append((r, code[max(0, r - 3) : r + 2].hex(), stub_to_ovr[seg_idx]))

        ovr_summaries.append(
            (oid, ovr, strs, called_ovrs, data_segs_used, non_call_ovr_relocs)
        )

    for oid, ovr, strs, called_ovrs, data_segs_used, non_call in ovr_summaries:
        sample = " | ".join(repr(x[:38]) for x in strs[:4])
        top_data = ",".join(f"s{k}:{v}" for k, v in data_segs_used.most_common(3))
        print(
            f"ovr[{oid:2d}] seg[{ovr['seg_index']:2d}] {ovr['code_size']:5d}B "
            f"{ovr['thunk_count']:2d}fn in={call_in_count[oid]:3d} [{top_data:18s}] "
            f"({len(strs):2d} strs): {sample}"
        )

    all_non_call = [(oid, nc) for oid, _, _, _, _, nc in ovr_summaries if nc]
    print(f"\nNon-CALL-FAR relocations referencing overlay stub segments: {sum(len(x[1]) for x in all_non_call)}")
    for oid, nc in all_non_call[:10]:
        print(f"  ovr[{oid:2d}]: {nc[:5]}")


if __name__ == "__main__":
    analyze(Path(sys.argv[1]), Path(sys.argv[2]))
