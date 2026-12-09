#!/usr/bin/env python3
"""
Compare a compiled Borland C++ 3.1 OMF .OBJ file against an original overlay
(or resident segment) from STRONG.EXE, masking out OMF FIXUPP relocation bytes.

Usage:
    python3 tools/diff_obj.py build/OVR04.OBJ original/STRONG.EXE docs/segment_map.json --ovr 4
    python3 tools/diff_obj.py build/OVR04.OBJ original/STRONG.EXE docs/segment_map.json --ovr 4 --disasm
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
    parser = argparse.ArgumentParser(description="Diff compiled BCC .OBJ against STRONG.EXE overlay")
    parser.add_argument("obj", type=Path, help="Compiled OMF .OBJ file")
    parser.add_argument("exe", type=Path, help="Original STRONG.EXE")
    parser.add_argument("seg_map", type=Path, help="docs/segment_map.json")
    parser.add_argument("--ovr", type=int, required=True, help="Overlay ID (0..50)")
    parser.add_argument("--disasm", action="store_true", help="Show side-by-side disassembly diff")
    args = parser.parse_args()

    exe = args.exe.read_bytes()
    smap = json.loads(args.seg_map.read_text())
    ovr = smap["overlays"][args.ovr]
    orig = exe[ovr["file_offset"] : ovr["file_offset"] + ovr["code_size"]]

    comp, mask, pubs = extract_obj_code(args.obj)
    print(f"Overlay OVR_{args.ovr:02d}: original={len(orig)} bytes, compiled={len(comp)} bytes (delta={len(comp) - len(orig):+d})")
    if pubs:
        print("  Compiled publics:", ", ".join(f"{sym}@+{off:04x}" for off, sym in pubs))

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
        diff = list(difflib.unified_diff(d_orig, d_comp, fromfile=f"orig_ovr{args.ovr:02d}", tofile=args.obj.name, lineterm=""))
        if diff:
            print("\n--- Disassembly diff (first 80 lines) ---")
            for line in diff[:80]:
                print(line)


if __name__ == "__main__":
    main()
