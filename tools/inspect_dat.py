#!/usr/bin/env python3
"""
Inspect and extract resources from STRONG.DAT.

Format:
  - Bytes 0..3: uint32 LE directory offset (dir_off)
  - Bytes 4..dir_off-1: packed resource payloads
  - Bytes dir_off..EOF: array of 21-byte directory records:
      uint8  flags
      uint32 offset
      uint32 size
      uint8  reserved[12] (zeroed on disk; runtime cache pointers)

Usage:
    python3 tools/inspect_dat.py original/STRONG.DAT
    python3 tools/inspect_dat.py original/STRONG.DAT --extract extracted/dat
"""

import argparse
import collections
import struct
from pathlib import Path


def parse_dat(path: Path):
    data = path.read_bytes()
    dir_off = struct.unpack_from("<I", data, 0)[0]
    rem = len(data) - dir_off
    if rem % 21 != 0:
        raise ValueError(f"Unexpected directory size {rem} (not divisible by 21)")
    count = rem // 21
    entries = []
    for i in range(count):
        rec = data[dir_off + i * 21 : dir_off + (i + 1) * 21]
        flag = rec[0]
        off, sz = struct.unpack_from("<II", rec, 1)
        payload_type = data[off] if sz > 0 and off < len(data) else None
        entries.append(
            {
                "id": i,
                "flag": flag,
                "offset": off,
                "size": sz,
                "first_byte": payload_type,
            }
        )
    return data, dir_off, entries


def main() -> None:
    parser = argparse.ArgumentParser(description="Inspect and extract STRONG.DAT")
    parser.add_argument("dat", type=Path, help="Path to STRONG.DAT")
    parser.add_argument("--extract", type=Path, help="Extract all resources into directory")
    args = parser.parse_args()

    data, dir_off, entries = parse_dat(args.dat)
    print(f"File: {args.dat.name} ({len(data)} bytes)")
    print(f"Directory offset: {dir_off:#x} ({len(entries)} entries)")

    type_counts = collections.Counter(e["first_byte"] for e in entries)
    print("First-byte distribution (top 15):")
    for k, v in type_counts.most_common(15):
        label = f"{k:#04x}" if k is not None else "empty"
        print(f"  {label}: {v:5d} entries")

    if args.extract:
        args.extract.mkdir(parents=True, exist_ok=True)
        for e in entries:
            out = args.extract / f"res_{e['id']:04d}.bin"
            out.write_bytes(data[e["offset"] : e["offset"] + e["size"]])
        print(f"Extracted {len(entries)} resources to {args.extract}")


if __name__ == "__main__":
    main()
