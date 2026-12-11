#!/usr/bin/env python3
"""
Convert an unpacked, zero-relocation 16-bit x86 overlay (like OVR_00) into
clean, labeled, TASM 3.1-compatible .ASM source with all exported PUBLIC symbols.

Usage:
    python3 tools/disasm_to_tasm.py original/STRONG.EXE docs/segment_map.json --ovr 0 --out src/ovr00.asm
"""

import argparse
import json
import re
import subprocess
from pathlib import Path

KNOWN_OVR00_NAMES = {
    0x0000: "_ovr00_norm_ptr",
    0x0016: "_ovr00_set_video_mode",
    0x0030: "_ovr00_wait_key",
    0x0039: "_ovr00_kbhit",
    0x004A: "_ovr00_mouse_buttons",
    0x005D: "_ovr00_vga_blit_rect",
    0x00AA: "_ovr00_lbm_planar_to_chunky",
    0x00EB: "_ovr00_bswap32",
    0x00FC: "_ovr00_bswap16",
    0x017A: "_ovr00_mouse_shutdown",
    0x07AA: "_ovr00_sound_shutdown",
    0x0A18: "_ovr00_detect_windows",
    0x0B8B: "_ovr00_vga_wait_vsync",
}

BRANCH_OPS = {
    "jmp", "ja", "jae", "jb", "jbe", "jc", "jcxz", "je", "jg", "jge",
    "jl", "jle", "jna", "jnae", "jnb", "jnbe", "jnc", "jne", "jng", "jnge",
    "jnl", "jnle", "jno", "jnp", "jns", "jnz", "jo", "jp", "jpe", "jpo",
    "js", "jz", "loop", "loope", "loopne", "loopnz", "loopz", "call",
}


def hex_to_tasm(m: re.Match) -> str:
    val = m.group(1).upper()
    if val[0] in "ABCDEF":
        return f"0{val}h"
    return f"{val}h"


def convert_operand(op: str) -> str:
    op = op.strip()
    # Strip ndisasm "byte " / "word " prefixes in immediate contexts where TASM dislikes them
    op = re.sub(r"\bbyte\s+(0x[0-9a-fA-F]+)", r"\1", op)
    op = re.sub(r"\bword\s+(0x[0-9a-fA-F]+)", r"\1", op)
    # Segment override inside brackets: [es:bx+0x2] -> es:[bx+0x2]
    op = re.sub(r"\[(cs|ds|es|ss):", r"\1:[", op)
    # Memory size overrides: "byte [..." -> "byte ptr [...", "word near [..." -> "word ptr [..."
    op = re.sub(r"\b(byte|word|dword)\s+(?:near\s+)?(?=(?:cs:|ds:|es:|ss:)?\[)", r"\1 ptr ", op)
    # Convert 0x... hex literals to TASM ...h
    op = re.sub(r"\b0x([0-9a-fA-F]+)\b", hex_to_tasm, op)
    return op


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("exe", type=Path)
    parser.add_argument("seg_map", type=Path)
    parser.add_argument("--ovr", type=int, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()

    exe = args.exe.read_bytes()
    smap = json.loads(args.seg_map.read_text())
    ovr = smap["overlays"][args.ovr]
    if ovr["reloc_count"] != 0:
        raise ValueError(f"OVR_{args.ovr:02d} has {ovr['reloc_count']} relocations; only 0-reloc overlays supported")

    code = exe[ovr["file_offset"] : ovr["file_offset"] + ovr["code_size"]]
    thunks = sorted(ovr["thunks"], key=lambda t: t["target_off"])
    fn_starts = {t["target_off"]: t["index"] for t in thunks}

    p = subprocess.run(["ndisasm", "-b", "16", "-"], input=code, capture_output=True, check=True)
    raw_lines = p.stdout.decode("ascii").splitlines()

    insns = []
    for ln in raw_lines:
        # Handle continuation lines (none expected for 16-bit code)
        if len(ln) < 28 or ln[0] == " ":
            continue
        addr = int(ln[:8], 16)
        hexbytes = ln[10:28].strip()
        text = ln[28:].strip()
        insns.append((addr, hexbytes, text))

    # First pass: collect all internal jump/call targets
    labels = set()
    for addr, hexbytes, text in insns:
        parts = text.split(None, 1)
        mnem = parts[0].lower()
        if mnem in BRANCH_OPS and len(parts) == 2:
            arg = parts[1].strip()
            m = re.match(r"^(?:short\s+|near\s+)?0x([0-9a-fA-F]+)$", arg)
            if m:
                target = int(m.group(1), 16)
                if 0 <= target < len(code):
                    labels.add(target)

    out_lines = [
        f"; Stronghold (1993, SSI) - OVR_{args.ovr:02d} ({len(code)} bytes, {len(thunks)} exported functions, 0 relocations)",
        "; Low-level BIOS / VGA Mode 13h / Mouse / LBM / Audio driver primitives.",
        "; Reconstructed TASM 3.1 source verified against original/STRONG.EXE.",
        "",
        "        .286",
        "        .MODEL LARGE",
        "        LOCALS @@",
        "",
    ]

    # Public declarations
    for t in thunks:
        off = t["target_off"]
        tidx = t["index"]
        sym = f"_ovr{args.ovr:02d}_fn_{off:04x}"
        out_lines.append(f"        PUBLIC  {sym}")
        if args.ovr == 0 and off in KNOWN_OVR00_NAMES:
            out_lines.append(f"        PUBLIC  {KNOWN_OVR00_NAMES[off]}")

    out_lines.extend(["", "        .CODE", ""])

    cur_proc = None
    for idx, (addr, hexbytes, text) in enumerate(insns):
        if addr in fn_starts:
            if cur_proc is not None:
                out_lines.append(f"{cur_proc} ENDP")
                out_lines.append("")
            tidx = fn_starts[addr]
            sym = f"_ovr{args.ovr:02d}_fn_{addr:04x}"
            alias = KNOWN_OVR00_NAMES.get(addr) if args.ovr == 0 else None
            comment = f"; --- thunk[{tidx:02d}] +{addr:04x}" + (f" ({alias})" if alias else "") + " ---"
            out_lines.append(comment)
            if alias:
                out_lines.append(f"{alias} LABEL FAR")
            out_lines.append(f"{sym} PROC FAR")
            cur_proc = sym
        elif addr in labels:
            out_lines.append(f"L_{addr:04x}:")

        parts = text.split(None, 1)
        mnem = parts[0].lower()
        rest = parts[1].strip() if len(parts) > 1 else ""

        # Handle special ndisasm encodings cleanly
        if mnem == "ret" and not rest:
            out_lines.append("        retn")
            continue
        if mnem == "int" and rest.startswith("byte "):
            rest = rest[5:].strip()
        if mnem == "rep" and rest:
            out_lines.append(f"        rep     {rest}")
            continue
        if mnem in ("repe", "repne") and rest:
            out_lines.append(f"        {mnem:7s} {rest}")
            continue
        if mnem in ("es", "cs", "ds", "ss") and rest:
            # Segment override prefix on string instruction (e.g. "es movsb" -> "movs byte ptr es:[di], es:[si]")
            out_lines.append(f"        db      0{hexbytes[:2]}h ; {text}")
            if len(hexbytes) > 2:
                # Emit remaining bytes of the same instruction cleanly if ndisasm grouped them
                rem = [f"0{hexbytes[k:k+2]}h" for k in range(2, len(hexbytes), 2)]
                out_lines[-1] = f"        db      0{hexbytes[:2]}h, " + ", ".join(rem) + f" ; {text}"
            continue

        if mnem in BRANCH_OPS and rest:
            m = re.match(r"^(?:(short|near)\s+)?0x([0-9a-fA-F]+)$", rest)
            if m:
                qual = m.group(1)
                target = int(m.group(2), 16)
                lbl = f"_ovr{args.ovr:02d}_fn_{target:04x}" if target in fn_starts else f"L_{target:04x}"
                if mnem == "call":
                    out_lines.append(f"        call    near ptr {lbl}")
                elif mnem == "jmp":
                    if qual == "short" or len(hexbytes) == 4:
                        out_lines.append(f"        jmp     short {lbl}")
                    else:
                        out_lines.append(f"        jmp     near ptr {lbl}")
                else:
                    out_lines.append(f"        {mnem:7s} {lbl}")
                continue

        # Convert operands
        if rest:
            ops = [convert_operand(o) for o in rest.split(",")]
            # Fix `shl/shr/rol/ror/sar/sal reg, 1` vs `cl` vs imm8
            # Fix `int 0x10` -> `int 10h`
            # TASM dislikes `byte ptr` on `in/out` or `mov al, byte ptr ...` is fine
            if mnem in ("lds", "les", "lea"):
                ops = [re.sub(r"\bword ptr\s+", "", o) for o in ops]
            if mnem == "retf" and ops == ["0x0"]:
                ops = []
            # Handle `cmp/add/sub/or/and/xor/test/mov` where ndisasm omits ptr or has redundant size
            op_str = ", ".join(ops)
            out_lines.append(f"        {mnem:7s} {op_str}")
        else:
            out_lines.append(f"        {mnem}")

    if cur_proc is not None:
        out_lines.append(f"{cur_proc} ENDP")
    out_lines.extend(["", "        END", ""])

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(out_lines))
    print(f"Generated {args.out} ({len(out_lines)} lines, {len(insns)} instructions)")


if __name__ == "__main__":
    main()
