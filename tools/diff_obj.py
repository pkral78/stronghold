#!/usr/bin/env python3
"""
Compare a compiled Borland C++ 3.1 / TASM OMF .OBJ file against an original
overlay (--ovr) or resident code segment (--res) from STRONG.EXE, masking out
OMF FIXUPP relocation bytes.

Usage:
    python3 tools/diff_obj.py build/OVR04.OBJ original/STRONG.EXE docs/segment_map.json --ovr 4
    python3 tools/diff_obj.py build/RES03.OBJ original/STRONG.EXE docs/segment_map.json --res 3
    python3 tools/diff_obj.py build/RES00.OBJ original/STRONG.EXE docs/segment_map.json --res 0 --slice 0x260:0x81a
"""

import argparse
import difflib
import json
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from match_borland_lib import parse_omf_modules


def disasm16(buf: bytes) -> list[str]:
    p = subprocess.run(["ndisasm", "-b", "16", "-"], input=buf, capture_output=True, check=True)
    return p.stdout.decode("ascii", "replace").splitlines()


def extract_obj_code(obj_path: Path) -> tuple[bytes, bytes, list[tuple[int, str]]]:
    mods = parse_omf_modules(obj_path.read_bytes())
    if not mods:
        raise ValueError(f"No OMF modules found in {obj_path}")
    m = mods[0]
    for seg_idx, code_buf in m["code"].items():
        seg_meta = m["segs"][seg_idx]
        if seg_meta and ("CODE" in seg_meta["class"].upper() or "TEXT" in seg_meta["name"].upper()):
            pubs = sorted((off, sym) for s_i, off, sym in m["publics"] if s_i == seg_idx)
            return bytes(code_buf), bytes(m["mask"][seg_idx]), pubs
    raise ValueError(f"No CODE segment found in {obj_path}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Diff compiled BCC/TASM .OBJ against STRONG.EXE")
    parser.add_argument("obj", type=Path, help="Compiled OMF .OBJ file")
    parser.add_argument("exe", type=Path, help="Original STRONG.EXE")
    parser.add_argument("seg_map", type=Path, help="docs/segment_map.json")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--ovr", type=int, help="Overlay ID (0..50)")
    group.add_argument("--res", type=int, help="Resident segment index (0..4)")
    parser.add_argument("--slice", type=str, default=None, help="Optional hex byte range start:end within segment")
    parser.add_argument("--disasm", action="store_true", help="Show side-by-side disassembly diff")
    args = parser.parse_args()

    exe = args.exe.read_bytes()
    smap = json.loads(args.seg_map.read_text())
    hdr = smap["mz"]["hdr_size"]

    if args.ovr is not None:
        ovr = smap["overlays"][args.ovr]
        orig = exe[ovr["file_offset"] : ovr["file_offset"] + ovr["code_size"]]
        label = f"OVR_{args.ovr:02d}"
    else:
        seg = smap["segments"][args.res]
        base_off = hdr + seg["seg"] * 16 + seg["extra"]
        orig = exe[base_off : base_off + seg["size"]]
        label = f"RES_seg[{args.res}]"

    if args.slice:
        s_str, e_str = args.slice.split(":")
        s_i = int(s_str, 0) if s_str else 0
        e_i = int(e_str, 0) if e_str else len(orig)
        orig = orig[s_i:e_i]
        label += f"[{s_i:#x}:{e_i:#x}]"

    comp, mask, pubs = extract_obj_code(args.obj)
    print(f"{label}: original={len(orig)} bytes, compiled={len(comp)} bytes (delta={len(comp) - len(orig):+d})")
    if pubs:
        print("  Compiled publics:", ", ".join(f"{sym}@+{off:04x}" for off, sym in pubs[:12]))
        if len(pubs) > 12:
            print(f"  ... and {len(pubs) - 12} more publics")

    min_len = min(len(orig), len(comp))
    fixed_total = 0
    fixed_match = 0
    mismatches = []
    for i in range(min_len):
        if mask[i]:
            fixed_total += 1
            if orig[i] == comp[i]:
                fixed_match += 1
            else:
                mismatches.append((i, orig[i], comp[i]))

    pct = (100.0 * fixed_match / fixed_total) if fixed_total else 0.0
    print(f"  Masked byte match: {fixed_match}/{fixed_total} ({pct:.2f}%), mismatches={len(mismatches)}")
    if mismatches:
        preview = ", ".join(f"+{i:04x}(orig={o:02x},comp={c:02x})" for i, o, c in mismatches[:12])
        print(f"  First mismatches: {preview}")

    if args.disasm or mismatches or len(orig) != len(comp):
        d_orig = disasm16(orig)
        d_comp = disasm16(comp)
        diff = list(difflib.unified_diff(d_orig, d_comp, fromfile=f"orig_{label}", tofile=args.obj.name, lineterm=""))
        if diff:
            print("\n--- Disassembly diff (first 80 lines) ---")
            for line in diff[:80]:
                print(line)


if __name__ == "__main__":
    main()
