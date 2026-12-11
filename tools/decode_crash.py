#!/usr/bin/env python3
"""Decode CRASH.BIN captured by TRAP06.COM against build/STRONG.MAP."""
import re
import struct
import subprocess
import sys


def load_map(map_path):
    segs = []
    syms = []
    text = open(map_path, errors="replace").read()
    for m in re.finditer(
        r"^\s*([0-9A-F]{5})H\s+([0-9A-F]{5})H\s+([0-9A-F]{5})H\s+(\S+)\s+(\S+)",
        text,
        re.M,
    ):
        start, stop, length = int(m.group(1), 16), int(m.group(2), 16), int(m.group(3), 16)
        segs.append((start, stop, length, m.group(4), m.group(5)))
    for m in re.finditer(r"^\s*([0-9A-F]{4}):([0-9A-F]{4})\s+(\S+)", text, re.M):
        s, o, name = int(m.group(1), 16), int(m.group(2), 16), m.group(3)
        syms.append((s, o, name))
    syms = sorted(set(syms))
    return segs, syms


def lookup_addr(rel_seg, off, segs, syms):
    lin = rel_seg * 16 + off
    seg_hit = None
    for start, stop, length, name, cls in segs:
        if start <= lin <= stop and length > 0:
            seg_hit = (name, cls, lin - start)
            break
    best_sym = None
    for s, o, name in syms:
        if s == rel_seg and o <= off:
            if best_sym is None or o > best_sym[1]:
                best_sym = (name, o)
    parts = []
    if seg_hit:
        parts.append(f"{seg_hit[0]} ({seg_hit[1]}) +0x{seg_hit[2]:04x}")
    if best_sym:
        parts.append(f"{best_sym[0]}+0x{off - best_sym[1]:04x}")
    return " | ".join(parts) if parts else "unknown (heap/overlay-buf/external)"


def main():
    crash_path = sys.argv[1] if len(sys.argv) > 1 else "/tmp/strong_play/CRASH.BIN"
    map_path = sys.argv[2] if len(sys.argv) > 2 else "build/STRONG.MAP"
    b = open(crash_path, "rb").read()
    assert len(b) in (96, 160), f"Unexpected CRASH.BIN size: {len(b)}"

    ax, bx, cx, dx, si, di, bp, ds, es = struct.unpack_from("<9H", b, 0)
    f_ip, f_cs, f_fl = struct.unpack_from("<3H", b, 18)
    o_sp, o_ss, psp = struct.unpack_from("<3H", b, 24)
    code = b[32:48]
    if len(b) == 160:
        caller_code = b[48:80]
        stk = struct.unpack_from("<40H", b, 80)
    else:
        caller_code = None
        stk = struct.unpack_from("<24H", b, 48)

    load_seg = psp + 0x10
    rel_cs = (f_cs - load_seg) & 0xFFFF
    rel_ds = (ds - load_seg) & 0xFFFF
    rel_ss = (o_ss - load_seg) & 0xFFFF

    segs, syms = load_map(map_path)

    print("=== STRONGHOLD INT 06h (#UD) CRASH REPORT ===")
    print(f"PSP={psp:04X}  LOAD_SEG={load_seg:04X}")
    print(f"FAULT CS:IP = {f_cs:04X}:{f_ip:04X}  (rel {rel_cs:04X}:{f_ip:04X})  FLAGS={f_fl:04X}")
    print(f"  MAP: {lookup_addr(rel_cs, f_ip, segs, syms)}")
    print(f"AX={ax:04X} BX={bx:04X} CX={cx:04X} DX={dx:04X} SI={si:04X} DI={di:04X} BP={bp:04X}")
    print(f"DS={ds:04X}(rel {rel_ds:04X}) ES={es:04X} SS:SP={o_ss:04X}:{o_sp:04X}(rel SS {rel_ss:04X})")
    print(f"FAULT BYTES:  {code.hex(' ')}")
    if caller_code is not None:
        c_ip, c_cs = stk[0], stk[1]
        print(f"CALLER {c_cs:04X}:{(c_ip-16)&0xFFFF:04X}..{(c_ip+16)&0xFFFF:04X} (ret={c_cs:04X}:{c_ip:04X}):")
        print(f"  [-16.. -1]: {caller_code[:16].hex(' ')}")
        print(f"  [  0..+15]: {caller_code[16:].hex(' ')}")
    print("STACK WORDS:")
    for i in range(0, len(stk), 4):
        row = " ".join(f"{stk[i+j]:04X}" for j in range(4))
        print(f"  [SP+{i*2:02X}]: {row}")


if __name__ == "__main__":
    main()
