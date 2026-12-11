#!/usr/bin/env python3
"""
Inspect DGROUP (seg[80]) and far data segments (seg[6..22]) in STRONG.EXE,
plus catalog all global variable offsets referenced by resident code and overlays.

Usage:
    python3 tools/inspect_data.py original/STRONG.EXE docs/segment_map.json
"""

import json
import struct
import sys
from collections import Counter
from pathlib import Path


def main() -> None:
    exe = Path(sys.argv[1]).read_bytes()
    smap = json.loads(Path(sys.argv[2]).read_text())
    hdr = smap["mz"]["hdr_size"]
    segs = smap["segments"]

    d = segs[80]
    dbytes = exe[hdr + d["seg"] * 16 : hdr + d["seg"] * 16 + d["size"]]
    last_nz = max((i for i, b in enumerate(dbytes) if b != 0), default=0)
    print(f"DGROUP (seg[80], {d['seg']:04x}:0000): size={len(dbytes):#x} ({len(dbytes)} B), last_nz={last_nz:#x}")

    print("\nFar data segments (seg[6..22]):")
    for idx in range(6, 23):
        s = segs[idx]
        if s["flags"] != 0 or s["size"] == 0:
            continue
        buf = exe[hdr + s["seg"] * 16 : hdr + s["seg"] * 16 + s["size"]]
        nz = sum(1 for b in buf if b != 0)
        last = max((i for i, b in enumerate(buf) if b != 0), default=-1)
        print(
            f"  seg[{idx:2d}] {s['seg']:04x}:0000  size={s['size']:5d} ({s['size']:#06x})  "
            f"nz={nz:5d}  last_nz={last:#06x}  first16={buf[:16].hex()}"
        )

    # Check resident relocations targeting DGROUP vs far data segments
    lfarlc = smap["mz"]["lfarlc"]
    crlc = smap["mz"]["crlc"]
    reloc_targets = Counter()
    for i in range(crlc):
        off, seg = struct.unpack_from("<HH", exe, lfarlc + i * 4)
        val = struct.unpack_from("<H", exe, hdr + seg * 16 + off)[0]
        reloc_targets[val] += 1

    print("\nTop 15 resident MZ relocation target paragraphs:")
    seg_by_para = {s["seg"]: s for s in segs if s["size"] > 0}
    for para, cnt in reloc_targets.most_common(15):
        sm = seg_by_para.get(para)
        desc = f"seg[{sm['index']}] {sm['kind']} ({sm['size']}B)" if sm else "unmapped"
        print(f"  {para:04x}: {cnt:4d} refs  ({desc})")

    # Inspect key known DGROUP offsets from OVR_04, seg[1], seg[3]
    print("\nKey DGROUP initialized values:")
    checks = [
        (0x0094, 16, "empty str / fmt"),
        (0x00e4, 8, "mouse x/y?"),
        (0x033e, 32, "err_msgs[] far ptrs"),
        (0x042c, 16, "text_x/y, vga_seg, mouse_active"),
        (0x04ce, 32, "cursor hotspots / flags"),
        (0x07ac, 32, "sound/buf flags"),
        (0x5dc8, 8, "ovr29 anim counts"),
    ]
    for off, sz, label in checks:
        chunk = dbytes[off : off + sz]
        print(f"  DGROUP[{off:04x}] ({label:28s}): {chunk.hex()}")


if __name__ == "__main__":
    main()
