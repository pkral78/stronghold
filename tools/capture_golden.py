#!/usr/bin/env python3
"""
Capture v1.0 golden reference VGA Mode 13h framebuffers, 6-bit DAC palettes,
and RNG reference bytes from original/STRONG.EXE in headless DOSBox-X.

Outputs in /tmp/strong_golden/:
  - title.vga, title.pal
  - view3d.vga, view3d.pal
  - map2d.vga, map2d.pal
  - scrolled.vga, scrolled.pal
  - rng_12345678.bin
  - manifest.json
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

REPO_ROOT = Path(__file__).resolve().parent.parent
ORIGINAL_DIR = REPO_ROOT / "original"
STAGE_DIR = Path("/tmp/strong_golden_run")
OUT_DIR = Path("/tmp/strong_golden")

SNAPVGA_ASM = r"""
bits 16
org 0x100

start:
    jmp install

old16_off dw 0
old16_seg dw 0
in_snap   db 0
save_sp   dw 0
save_ss   dw 0
fname     db 'C:\CAP00.RAW', 0

new16:
    cmp byte [cs:in_snap], 0
    jne .chain
    cmp ah, 0x01
    je .peek
    cmp ah, 0x11
    je .peek
    cmp ah, 0x00
    je .wait
    cmp ah, 0x10
    je .wait
.chain:
    jmp far [cs:old16_off]

.peek:
.peek_loop:
    push ax
    pushf
    call far [cs:old16_off]
    jz .peek_empty
    cmp al, 'z'
    jne .peek_got_key
    pop ax
    push ax
    dec ah
    pushf
    call far [cs:old16_off]
    call do_capture
    pop ax
    jmp .peek_loop

.peek_empty:
    push bp
    mov bp, sp
    or word [bp+8], 0x0040
    pop bp
    pop ax
    iret

.peek_got_key:
    push bp
    mov bp, sp
    and word [bp+8], 0xFFBF
    pop bp
    add sp, 2
    iret

.wait:
.wait_loop:
    push ax
    pushf
    call far [cs:old16_off]
    cmp al, 'z'
    jne .wait_got_key
    call do_capture
    pop ax
    jmp .wait_loop

.wait_got_key:
    add sp, 2
    iret

do_capture:
    mov byte [cs:in_snap], 1
    mov [cs:save_ss], ss
    mov [cs:save_sp], sp
    push cs
    pop ss
    mov sp, snap_stack_top
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push ds
    push es
    sti
    cld

    push cs
    pop ds
    mov dx, fname
    xor cx, cx
    mov ah, 0x3C
    int 0x21
    jc .done
    mov bx, ax

    xor si, si
    mov bp, 16
.vga_loop:
    mov ax, 0xA000
    mov ds, ax
    push cs
    pop es
    mov di, copy_buf
    mov cx, 2000
    rep movsw
    push si
    push cs
    pop ds
    mov dx, copy_buf
    mov cx, 4000
    mov ah, 0x40
    int 0x21
    pop si
    dec bp
    jnz .vga_loop

    mov dx, 0x3C7
    xor al, al
    out dx, al
    mov dx, 0x3C9
    push cs
    pop es
    mov di, copy_buf
    mov cx, 768
.pal_loop:
    in al, dx
    stosb
    loop .pal_loop

    push cs
    pop ds
    mov dx, copy_buf
    mov cx, 768
    mov ah, 0x40
    int 0x21

    mov ah, 0x3E
    int 0x21

    inc byte [cs:fname + 7]
    cmp byte [cs:fname + 7], '9' + 1
    jb .done
    mov byte [cs:fname + 7], '0'
    inc byte [cs:fname + 6]

.done:
    pop es
    pop ds
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    cli
    mov ss, [cs:save_ss]
    mov sp, [cs:save_sp]
    sti
    mov byte [cs:in_snap], 0
    ret

copy_buf:
    times 4000 db 0
    times 256 db 0
snap_stack_top:
tsr_end:

install:
    mov ax, 0x3516
    int 0x21
    mov [old16_off], bx
    mov [old16_seg], es
    mov dx, new16
    mov ax, 0x2516
    int 0x21
    mov dx, tsr_end
    add dx, 15
    shr dx, 4
    mov ax, 0x3100
    int 0x21
"""

# Exact 8086 implementation of src/res00.asm _rng_seed / _rng_next_byte
RNGCAP_ASM = r"""
bits 16
org 0x100

start:
    push cs
    pop ds
    push cs
    pop es

    ; Seed 0x12345678UL (little-endian: 0x78, 0x56, 0x34, 0x12)
    push word 0x1234
    push word 0x5678
    call far_rng_seed_wrap
    add sp, 4

    xor si, si
.gen:
    call far_rng_next_wrap
    mov [out_buf + si], al
    inc si
    cmp si, 256
    jb .gen

    mov dx, rng_fname
    xor cx, cx
    mov ah, 0x3C
    int 0x21
    jc .fail
    mov bx, ax
    mov dx, out_buf
    mov cx, 256
    mov ah, 0x40
    int 0x21
    mov ah, 0x3E
    int 0x21
    mov ax, 0x4C00
    int 0x21

.fail:
    mov ax, 0x4C01
    int 0x21

far_rng_seed_wrap:
    push cs
    call _rng_seed
    ret

far_rng_next_wrap:
    push cs
    call _rng_next_byte
    ret

rng_state:
    times 6 db 0

_rng_next_byte:
    push bp
    mov bp, sp
    push si
    push di
    push es
    push ds
    push cx
    stc
    mov al, [cs:rng_state + 1]
    adc al, [cs:rng_state + 4]
    adc al, [cs:rng_state + 5]
    mov [cs:rng_state + 0], al
    std
    mov cx, 5
    mov ax, cs
    mov es, ax
    mov ds, ax
    mov si, rng_state + 4
    mov di, si
    inc di
    rep movsb
    cld
    mov al, [cs:rng_state + 0]
    pop cx
    pop ds
    pop es
    pop di
    pop si
    pop bp
    retf

_rng_seed:
    push bp
    mov bp, sp
    mov al, [bp + 6]
    xor al, 0x55
    mov [cs:rng_state + 1], al
    xor al, 0x55
    mov al, [bp + 7]
    xor al, 0x55
    mov [cs:rng_state + 2], al
    mov al, [bp + 8]
    xor al, 0x55
    mov [cs:rng_state + 3], al
    mov al, [bp + 9]
    xor al, 0x55
    mov [cs:rng_state + 4], al
    xor al, al
    mov [cs:rng_state + 0], al
    mov [cs:rng_state + 5], al
    mov cx, 0xC8
.warm:
    push cs
    call _rng_next_byte
    loop .warm
    pop bp
    retf

rng_fname db 'C:\RNG.BIN', 0
out_buf:
    times 256 db 0
"""

SNAPSHOTS = [
    ("CAP00.RAW", "title", "Stronghold Title Screen (g_res_9374)"),
    ("CAP01.RAW", "view3d", "SAVE.000 3D Isometric View"),
    ("CAP02.RAW", "map2d", "SAVE.000 2D Overhead Map"),
    ("CAP03.RAW", "scrolled", "SAVE.000 Scrolled View (right x2, down x2)"),
]

AUTOTYPE_SEQUENCE = (
    "AUTOTYPE -w 1.0 -p 0.5 "
    "enter , , , , , , , , , z , "
    "esc , , , , , up up enter , , , z , "
    "v , , z , "
    "right right down down , , z"
)


def stage_files() -> None:
    if STAGE_DIR.exists():
        shutil.rmtree(STAGE_DIR)
    (STAGE_DIR / "STRONG.SAV").mkdir(parents=True)

    for name in ("STRONG.EXE", "STRONG.DAT"):
        src = ORIGINAL_DIR / name
        if not src.is_file():
            raise FileNotFoundError(f"Missing original asset: {src}")
        shutil.copy2(src, STAGE_DIR / name)

    sav_src = ORIGINAL_DIR / "STRONG.SAV"
    for item in sav_src.iterdir():
        if item.is_file():
            shutil.copy2(item, STAGE_DIR / "STRONG.SAV" / item.name)

    # Ensure No-Sound GAME.CFG so dummy audio cannot stall SB DMA
    (STAGE_DIR / "STRONG.SAV" / "GAME.CFG").write_bytes(b"3\r\n3\r\n0\r\n1\r\n")


def assemble_com(name: str, asm_source: str) -> Path:
    asm_path = STAGE_DIR / f"{name}.asm"
    com_path = STAGE_DIR / f"{name}.COM"
    asm_path.write_text(asm_source, encoding="ascii")
    subprocess.run(
        ["nasm", "-f", "bin", str(asm_path), "-o", str(com_path)],
        check=True,
    )
    return com_path


def write_dosbox_conf() -> Path:
    conf_path = STAGE_DIR / "capture.conf"
    log_path = STAGE_DIR / "capture.log"
    conf_path.write_text(
        f"""[sdl]
output=surface
autolock=false

[dosbox]
machine=svga_s3
memsize=16

[log]
logfile={log_path}
fileio=false
vga=false
misc=false

[render]
frameskip=10

[cpu]
core=normal
cputype=386
cycles=100000

[dos]
xms=true
ems=true
umb=true

[mixer]
nosound=true

[sblaster]
sbtype=sb16

[autoexec]
mount c {STAGE_DIR}
c:
RNGCAP.COM
SNAPVGA.COM
{AUTOTYPE_SEQUENCE}
STRONG.EXE
""",
        encoding="ascii",
    )
    return conf_path


def render_preview_png(vga: bytes, pal: bytes, png_path: Path) -> None:
    rgb_palette = [min(255, (b * 255) // 63) for b in pal]
    img = Image.frombytes("P", (320, 200), vga)
    img.putpalette(rgb_palette)
    img.save(png_path)


def main() -> int:
    if not ORIGINAL_DIR.is_dir():
        print(f"ERROR: {ORIGINAL_DIR} not found", file=sys.stderr)
        return 1

    stage_files()
    assemble_com("SNAPVGA", SNAPVGA_ASM)
    assemble_com("RNGCAP", RNGCAP_ASM)
    conf_path = write_dosbox_conf()

    env = os.environ.copy()
    env["SDL_VIDEODRIVER"] = "dummy"
    env["SDL_AUDIODRIVER"] = "dummy"

    print("Running original/STRONG.EXE in headless DOSBox-X (time-limit 35s)...")
    subprocess.run(
        ["dosbox-x", "-fastlaunch", "-conf", str(conf_path), "-time-limit", "35"],
        env=env,
        check=False,
    )

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    manifest: dict[str, object] = {
        "autotype": AUTOTYPE_SEQUENCE,
        "snapshots": {},
    }

    for raw_name, out_stem, desc in SNAPSHOTS:
        raw_path = STAGE_DIR / raw_name
        if not raw_path.is_file():
            print(f"ERROR: Expected capture {raw_path} was not created!", file=sys.stderr)
            return 1
        raw = raw_path.read_bytes()
        if len(raw) != 64768:
            print(f"ERROR: {raw_path} size={len(raw)} (expected 64768)", file=sys.stderr)
            return 1

        vga = raw[:64000]
        pal = raw[64000:]
        uniq = len(set(vga))
        if uniq <= 100:
            print(f"ERROR: {out_stem} looks blank (unique colors={uniq} <= 100)", file=sys.stderr)
            return 1

        vga_out = OUT_DIR / f"{out_stem}.vga"
        pal_out = OUT_DIR / f"{out_stem}.pal"
        vga_out.write_bytes(vga)
        pal_out.write_bytes(pal)
        render_preview_png(vga, pal, STAGE_DIR / f"{out_stem}.png")

        print(f"Captured {out_stem}: vga={len(vga)} B, pal={len(pal)} B, unique_colors={uniq} ({desc})")
        manifest["snapshots"][out_stem] = {
            "description": desc,
            "vga_bytes": len(vga),
            "pal_bytes": len(pal),
            "unique_colors": uniq,
        }

    rng_src = STAGE_DIR / "RNG.BIN"
    if not rng_src.is_file() or len(rng_src.read_bytes()) != 256:
        print("ERROR: RNG.BIN missing or wrong size", file=sys.stderr)
        return 1
    rng_out = OUT_DIR / "rng_12345678.bin"
    rng_bytes = rng_src.read_bytes()
    rng_out.write_bytes(rng_bytes)
    manifest["rng_12345678_first16_hex"] = rng_bytes[:16].hex()
    print(f"Captured rng_12345678.bin: {len(rng_bytes)} B, first16={rng_bytes[:16].hex()}")

    (OUT_DIR / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
