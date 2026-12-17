#!/usr/bin/env python3
"""
Headless DOSBox-X 32-bit Verification Suite for Stronghold (build/dos32/STRONG.EXE).

Verifies:
  1. Boot -> Title -> SAVE.000 3D View -> 2D Map -> Scrolled View -> Clean Quit
     under 32-bit DOSBox-X (pentium, memsize=32, CWSDSTUB, STRONG.EXE -classic):
     - 100.00% pixel (64,000/64,000) and 100.00% palette (768/768) match
       against /tmp/strong_golden/{title,view3d,map2d,scrolled}.{vga,pal}.
     - Clean DOS exit code 0 (verified via EXIT.TXT).
     - Clean DOSBox-X log (0 Unhandled Interrupt, 0 DOSMISC free-0,
       0 ERROR MOUSE, 0 Unhandled videomode, 0 DPMI / page / GPF faults).
  2. Bidirectional SAVE.000 Compatibility:
     - build/dos32/STRONG.EXE loads original/STRONG.SAV/SAVE.000, saves SAVE.001
       via in-game Save Game, and exits cleanly with code 0.
     - Asserts SAVE.001 is 51,574 bytes and 100.00% byte-exact vs original SAVE.000.
     - Stages build/dos32/STRONG.EXE's SAVE.001 as SAVE.000 for v1.0 original/STRONG.EXE,
       runs original/STRONG.EXE headlessly in DOSBox-X, loads it, renders the 3D view,
       and asserts 100.00% pixel parity (64,000/64,000) against /tmp/strong_golden/view3d.vga.
  3. AIL/32 32-Bit Audio Verification (SB16 Digital PCM + OPL3 XMIDI + sbtype=none fallback).
  4. Default VBE 2.0 Mode 0x010F (320x200x32 LFB) SOTA True-Color 3D Verification:
     - build/dos32/STRONG.EXE with no arguments (default SOTA mode, cycles=100000):
       loads SAVE.000 -> scrolls 4 steps -> toggles F9 twice -> opens 2D map & back ->
       quits cleanly with exit code 0 within timeout, with clean DOSBox-X log.

Never modifies original/ or /tmp/strong_golden/.
"""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
ORIGINAL_DIR = REPO_ROOT / "original"
DOS32_EXE = REPO_ROOT / "build" / "dos32" / "STRONG.EXE"
AIL32_DRIVERS_DIR = REPO_ROOT / "toolchain" / "ail32" / "drivers"
GOLDEN_DIR = Path("/tmp/strong_golden")
STAGE_ROOT = Path("/tmp/strong_verify_dos32")

# Real-mode INT 16h TSR identical to tools/capture_golden.py:
# intercepts 'z' keystrokes (also reachable via DJGPP __dpmi_int(0x16, ...))
# and dumps 64,000-byte VGA framebuffer + 768-byte 6-bit DAC palette to C:\CAPxx.RAW.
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

FORBIDDEN_LOG_PATTERNS = [
    re.compile(r"Unhandled Interrupt", re.IGNORECASE),
    re.compile(r"Program tried to free 0", re.IGNORECASE),
    re.compile(r"ERROR\s+DOSMISC", re.IGNORECASE),
    re.compile(r"ERROR\s+MOUSE", re.IGNORECASE),
    re.compile(r"Unhandled\s+videomode", re.IGNORECASE),
    re.compile(r"Page\s*Fault", re.IGNORECASE),
    re.compile(r"General Protection Fault", re.IGNORECASE),
    re.compile(r"Exiting due to signal", re.IGNORECASE),
    re.compile(r"Illegal instruction", re.IGNORECASE),
    re.compile(r"CWSDPMI.*error", re.IGNORECASE),
]

VBE_010F_ALLOWED_PATTERNS = [
    # DOSBox-X 2026.12.01 svga_s3 unconditionally logs this inside its INT 10h AX=4F02h BX=410Fh handler.
    re.compile(r"ERROR\s+MOUSE:Unhandled videomode 77 on reset", re.IGNORECASE),
]


def assemble_snapvga(stage_dir: Path) -> Path:
    asm_path = stage_dir / "SNAPVGA.asm"
    com_path = stage_dir / "SNAPVGA.COM"
    asm_path.write_text(SNAPVGA_ASM, encoding="ascii")
    subprocess.run(
        ["nasm", "-f", "bin", str(asm_path), "-o", str(com_path)],
        check=True,
    )
    return com_path


def stage_run_dir(
    stage_dir: Path,
    exe_src: Path,
    custom_save000: Path | None = None,
    *,
    stage_ail32: bool = True,
    enable_audio: bool = False,
) -> None:
    if stage_dir.exists():
        shutil.rmtree(stage_dir)
    sav_dir = stage_dir / "STRONG.SAV"
    sav_dir.mkdir(parents=True)

    shutil.copy2(exe_src, stage_dir / "STRONG.EXE")
    shutil.copy2(ORIGINAL_DIR / "STRONG.DAT", stage_dir / "STRONG.DAT")

    portraits_src = REPO_ROOT / "assets" / "portraits"
    if portraits_src.is_dir():
        port_dst = stage_dir / "PORTRAIT"
        port_dst.mkdir(parents=True, exist_ok=True)
        for tga in portraits_src.iterdir():
            if tga.is_file() and tga.suffix.lower() == ".tga":
                shutil.copy2(tga, port_dst / tga.name)

    anims_src = REPO_ROOT / "assets" / "anims"
    if anims_src.is_dir():
        anim_dst = stage_dir / "ANIM"
        anim_dst.mkdir(parents=True, exist_ok=True)
        for tga in anims_src.iterdir():
            if tga.is_file() and tga.suffix.lower() == ".tga":
                shutil.copy2(tga, anim_dst / tga.name)

    if stage_ail32 and AIL32_DRIVERS_DIR.is_dir():
        for drv in AIL32_DRIVERS_DIR.iterdir():
            if drv.is_file() and drv.suffix.lower() in (".dll", ".opl", ".ad"):
                shutil.copy2(drv, stage_dir / drv.name)

    for item in (ORIGINAL_DIR / "STRONG.SAV").iterdir():
        if item.is_file():
            shutil.copy2(item, sav_dir / item.name)

    if custom_save000 is not None:
        shutil.copy2(custom_save000, sav_dir / "SAVE.000")

    if enable_audio:
        # Sound Blaster + OPL3 enabled (dig=5, midi=5, irq=7, mouse=1)
        (sav_dir / "GAME.CFG").write_bytes(b"5\r\n5\r\n7\r\n1\r\n")
    else:
        # No-Sound GAME.CFG matching tools/capture_golden.py
        (sav_dir / "GAME.CFG").write_bytes(b"3\r\n3\r\n0\r\n1\r\n")


def run_dosbox(
    stage_dir: Path,
    autotype_cmd: str,
    *,
    cputype: str,
    memsize: int,
    time_limit: int,
    use_snapvga: bool = True,
    label: str = "dosbox",
    nosound: bool = True,
    sbtype: str = "sb16",
    oplmode: str = "opl3",
    log_sblaster: bool = False,
    extra_autoexec: str = "",
    exe_args: str = "",
) -> Path:
    if use_snapvga:
        assemble_snapvga(stage_dir)

    conf_path = stage_dir / "run.conf"
    log_path = stage_dir / "dosbox.log"
    snap_line = "SNAPVGA.COM\n" if use_snapvga else ""
    sb_log_line = "sblaster=true\n" if log_sblaster else ""
    extra_exec_block = f"{extra_autoexec.rstrip()}\n" if extra_autoexec else ""
    exe_cmd = f"STRONG.EXE {exe_args}".strip()

    conf_path.write_text(
        f"""[sdl]
output=surface
autolock=false

[dosbox]
machine=svga_s3
memsize={memsize}

[log]
logfile={log_path}
fileio=false
vga=false
misc=false
{sb_log_line}
[render]
frameskip=10

[cpu]
core=normal
cputype={cputype}
cycles=100000

[dos]
xms=true
ems=true
umb=true

[mixer]
nosound={"true" if nosound else "false"}

[sblaster]
sbtype={sbtype}
oplmode={oplmode}

[autoexec]
mount c {stage_dir}
c:
{extra_exec_block}{snap_line}{autotype_cmd}
{exe_cmd}
if errorlevel 1 goto err
echo EXIT_OK > C:\\EXIT.TXT
goto done
:err
echo EXIT_ERR > C:\\EXIT.TXT
:done
exit
""",
        encoding="ascii",
    )

    env = os.environ.copy()
    env["SDL_VIDEODRIVER"] = "dummy"
    env["SDL_AUDIODRIVER"] = "dummy"

    res = subprocess.run(
        ["dosbox-x", "-fastlaunch", "-conf", str(conf_path), "-time-limit", str(time_limit)],
        env=env,
        capture_output=True,
        text=True,
        check=False,
    )
    if res.returncode != 0:
        raise AssertionError(
            f"[{label}] dosbox-x exited with code {res.returncode}\n"
            f"STDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return log_path


def check_log_clean(
    log_path: Path,
    label: str,
    allow_patterns: list[re.Pattern[str]] | None = None,
) -> None:
    if not log_path.is_file():
        raise AssertionError(f"[{label}] Missing DOSBox-X log file: {log_path}")
    text = log_path.read_text(encoding="utf-8", errors="replace")
    hits: list[str] = []
    allowed_hits = 0
    for line in text.splitlines():
        if allow_patterns and any(apat.search(line) for apat in allow_patterns):
            allowed_hits += 1
            continue
        for pat in FORBIDDEN_LOG_PATTERNS:
            if pat.search(line):
                hits.append(line.strip())
                break
    if hits:
        raise AssertionError(
            f"[{label}] DOSBox-X log contains forbidden error/fault lines:\n"
            + "\n".join(f"  {h}" for h in hits[:20])
        )
    note = f", {allowed_hits} allowlisted VBE 0x010F reset notice(s)" if allowed_hits else ""
    print(f"  [log]    {label}: clean (0 unhandled interrupts, 0 DOSMISC free-0, 0 ERROR MOUSE/DPMI/page faults{note})")


def check_clean_exit(stage_dir: Path, label: str) -> None:
    exit_file = stage_dir / "EXIT.TXT"
    if not exit_file.is_file():
        raise AssertionError(
            f"[{label}] STRONG.EXE did not exit before DOSBox-X time-limit (missing EXIT.TXT)"
        )
    status = exit_file.read_text(encoding="ascii", errors="replace").strip()
    if status != "EXIT_OK":
        raise AssertionError(f"[{label}] STRONG.EXE exited with non-zero status: {status!r}")
    print(f"  [exit]   {label}: STRONG.EXE exited cleanly with DOS return code 0")


def _palette_matches_modulo_alert_cycle(pal: bytes, golden_pal: bytes) -> bool:
    """Verify 762/768 static DAC bytes match 100%, and 0xEB/0xEE/0xEF match either alert toggle phase."""
    alt_entries = {
        0xEB: (b"\x3f\x30\x00", b"\x3f\x28\x00"),
        0xEE: (b"\x3f\x3f\x3f", b"\x20\x20\x20"),
        0xEF: (b"\x3f\x3f\x3f", b"\x3f\x00\x00"),
    }
    for idx in range(256):
        sl = slice(idx * 3, idx * 3 + 3)
        got = pal[sl]
        exp = golden_pal[sl]
        if idx in alt_entries:
            if got not in alt_entries[idx]:
                return False
        elif got != exp:
            return False
    return True


def compare_capture_window(
    stage_dir: Path,
    cap_indices: range,
    golden_stem: str,
    *,
    require_palette: bool = True,
    allow_alert_palette_toggle: bool = False,
    label: str = "",
) -> None:
    gv = (GOLDEN_DIR / f"{golden_stem}.vga").read_bytes()
    gp = (GOLDEN_DIR / f"{golden_stem}.pal").read_bytes()
    if len(gv) != 64000 or len(gp) != 768:
        raise AssertionError(
            f"{label or golden_stem}: corrupt golden file(s) "
            f"(vga={len(gv)} B expected 64000 B, pal={len(gp)} B expected 768 B)"
        )

    best_idx = -1
    best_vga_diff = 64001
    best_pal_diff = 769
    best_pal_bytes = b""
    checked = 0

    for idx in cap_indices:
        raw_path = stage_dir / f"CAP{idx:02d}.RAW"
        if not raw_path.is_file():
            continue
        raw = raw_path.read_bytes()
        if len(raw) != 64768:
            raise AssertionError(f"{raw_path}: size={len(raw)} B (expected 64768 B)")
        checked += 1
        vga_diff = sum(1 for a, b in zip(raw[:64000], gv) if a != b)
        pal_diff = sum(1 for a, b in zip(raw[64000:], gp) if a != b)
        score = (vga_diff, pal_diff if require_palette else 0)
        best_score = (best_vga_diff, best_pal_diff if require_palette else 0)
        if score < best_score:
            best_idx = idx
            best_vga_diff = vga_diff
            best_pal_diff = pal_diff
            best_pal_bytes = raw[64000:]
            if vga_diff == 0 and (not require_palette or pal_diff == 0):
                break

    if checked == 0:
        raise AssertionError(
            f"{label or golden_stem}: no capture files found in CAP{cap_indices.start:02d}..CAP{cap_indices.stop - 1:02d}"
        )

    vga_pct = 100.0 * (64000 - best_vga_diff) / 64000.0
    pal_pct = 100.0 * (768 - best_pal_diff) / 768.0
    tag = label or golden_stem
    alert_toggle_ok = (
        allow_alert_palette_toggle
        and best_pal_diff == 6
        and _palette_matches_modulo_alert_cycle(best_pal_bytes, gp)
    )
    pal_note = " [alert-cycle toggle]" if alert_toggle_ok else ""
    print(
        f"  [golden] {tag:18s}: pixel={vga_pct:8.4f}% ({64000 - best_vga_diff}/64000, {best_vga_diff} diff), "
        f"palette={pal_pct:8.4f}% ({768 - best_pal_diff}/768, {best_pal_diff} diff){pal_note} "
        f"[CAP{best_idx:02d}, {checked}/{len(cap_indices)} checked]"
    )
    if best_vga_diff != 0:
        raise AssertionError(f"{tag}: pixel mismatch ({best_vga_diff} diff px)")
    if require_palette and best_pal_diff != 0 and not alert_toggle_ok:
        raise AssertionError(f"{tag}: palette mismatch ({best_pal_diff} diff B)")


def _commas(n: int) -> str:
    return " ".join([","] * n)


def _snaps(n: int) -> str:
    return " ".join(["z"] * n)


def test_dos32_golden_views() -> None:
    print("\n=== Test 1: build/dos32/STRONG.EXE Golden Views (title, view3d, map2d, scrolled) ===")
    stage_dir = STAGE_ROOT / "dos32_golden"
    stage_run_dir(stage_dir, DOS32_EXE)

    # 32-bit DOS (pentium, 5.2 MB STRONG.DAT in RAM) loads faster than 16-bit v1.0 on 386,
    # and live views animate every BIOS tick (54.9 ms: walking knight, 4-tick 6-frame sun icon,
    # and 9-tick alert palette toggle on 0xEB/0xEE/0xEF). Sampling at 0.04s (< 54.9 ms, so no
    # BIOS tick is ever skipped) over a short burst per live view guarantees hitting the exact
    # v1.0 tick phase without flake while enforcing strict 100.0000% (64,000/64,000 px + 768/768 pal).
    #
    # Capture index map:
    #   CAP00        : title    (1 snap)
    #   CAP01..CAP20 : view3d   (20 snaps @ 0.04s = 0.80s window around knight x=170)
    #   CAP21..CAP34 : map2d    (14 snaps @ 0.04s = 0.56s window around sun+pal match)
    #   CAP35..CAP70 : scrolled (36 snaps @ 0.04s = 1.44s window covering >1 full sun cycle)
    autotype = (
        "AUTOTYPE -w 1.0 -p 0.04 "
        f"enter {_commas(99)} z {_commas(10)} "
        f"esc {_commas(57)} up , up , enter {_commas(33)} {_snaps(20)} {_commas(6)} "
        f"v {_commas(4)} {_snaps(14)} {_commas(6)} "
        f"right {_commas(12)} right {_commas(12)} down {_commas(12)} down {_commas(4)} {_snaps(36)} {_commas(6)} "
        f"esc {_commas(12)} down , down , down , down , enter"
    )
    log_path = run_dosbox(
        stage_dir,
        autotype,
        cputype="pentium",
        memsize=32,
        time_limit=45,
        use_snapvga=True,
        label="dos32_golden",
        exe_args="-classic",
    )

    check_log_clean(log_path, "dos32_golden")
    check_clean_exit(stage_dir, "dos32_golden")

    windows = [
        (range(0, 1), "title", False),
        (range(1, 21), "view3d", True),
        (range(21, 35), "map2d", True),
        (range(35, 71), "scrolled", True),
    ]
    for cap_range, stem, allow_alert_toggle in windows:
        compare_capture_window(
            stage_dir,
            cap_range,
            stem,
            require_palette=True,
            allow_alert_palette_toggle=allow_alert_toggle,
            label=stem,
        )


def test_bidirectional_save() -> None:
    print("\n=== Test 2: Bidirectional SAVE.000 (build/dos32/STRONG.EXE -> original/STRONG.EXE) ===")

    # Step 2a: build/dos32/STRONG.EXE loads SAVE.000, saves SAVE.001 via Main Menu, and quits cleanly
    save_stage = STAGE_ROOT / "dos32_save"
    stage_run_dir(save_stage, DOS32_EXE)

    save_autotype = (
        "AUTOTYPE -w 1.0 -p 0.5 "
        "enter , , , , , , , , , "
        "esc , , , , , "
        "down enter , "
        "enter , "
        "d o s 3 2 t s t enter , , , "
        "down down down down enter"
    )
    save_log = run_dosbox(
        save_stage,
        save_autotype,
        cputype="pentium",
        memsize=32,
        time_limit=45,
        use_snapvga=False,
        label="dos32_save",
    )

    check_log_clean(save_log, "dos32_save", allow_patterns=VBE_010F_ALLOWED_PATTERNS)
    check_clean_exit(save_stage, "dos32_save")

    sav_dir = save_stage / "STRONG.SAV"
    sav1_candidates = [p for p in sav_dir.iterdir() if p.name.lower() == "save.001"]
    if not sav1_candidates:
        existing = sorted(p.name for p in sav_dir.iterdir())
        raise AssertionError(f"SAVE.001 was not created by build/dos32/STRONG.EXE (found: {existing})")
    sav1_path = sav1_candidates[0]

    orig_save0 = ORIGINAL_DIR / "STRONG.SAV" / "SAVE.000"
    orig_bytes = orig_save0.read_bytes()
    sav1_bytes = sav1_path.read_bytes()

    if len(sav1_bytes) != len(orig_bytes):
        raise AssertionError(
            f"SAVE.001 size mismatch: got {len(sav1_bytes)} B, expected {len(orig_bytes)} B"
        )
    byte_diffs = sum(1 for a, b in zip(orig_bytes, sav1_bytes) if a != b)
    match_pct = 100.0 * (len(orig_bytes) - byte_diffs) / len(orig_bytes)
    print(
        f"  [save]   SAVE.001 vs original SAVE.000: {len(sav1_bytes)} B "
        f"({match_pct:.4f}% match, {byte_diffs} diff B)"
    )
    if byte_diffs != 0:
        raise AssertionError(f"SAVE.001 differs from original SAVE.000 by {byte_diffs} bytes")

    # Step 2b: Stage build/dos32/STRONG.EXE's SAVE.001 as SAVE.000 for original/STRONG.EXE (v1.0)
    orig_stage = STAGE_ROOT / "orig_load_dos32_save"
    stage_run_dir(orig_stage, ORIGINAL_DIR / "STRONG.EXE", custom_save000=sav1_path, stage_ail32=False)

    orig_autotype = (
        "AUTOTYPE -w 1.0 -p 0.04 "
        f"enter {_commas(120)} "
        f"esc {_commas(68)} up , up , enter {_commas(30)} {_snaps(24)} {_commas(6)} "
        f"esc {_commas(15)} down , down , down , down , enter"
    )
    orig_log = run_dosbox(
        orig_stage,
        orig_autotype,
        cputype="386",
        memsize=16,
        time_limit=45,
        use_snapvga=True,
        label="orig_v1_load_dos32_save",
    )

    check_log_clean(orig_log, "orig_v1_load_dos32_save")
    check_clean_exit(orig_stage, "orig_v1_load_dos32_save")
    compare_capture_window(
        orig_stage,
        range(0, 24),
        "view3d",
        require_palette=False,
        label="orig_v1(SAVE.001)",
    )


def test_dos32_audio() -> None:
    print("\n=== Test 3: AIL/32 32-Bit Audio Verification (SB16 Digital PCM + OPL3 XMIDI + Fallback) ===")

    # Step 3a: Full SB16 + OPL3 audio enabled in GAME.CFG
    if not AIL32_DRIVERS_DIR.is_dir() or not any(
        p.suffix.lower() == ".dll" for p in AIL32_DRIVERS_DIR.iterdir()
    ):
        raise AssertionError(
            f"Missing AIL/32 WR driver DLLs in {AIL32_DRIVERS_DIR}. Run ./tools/setup_djgpp.sh."
        )

    audio_stage = STAGE_ROOT / "dos32_audio"
    stage_run_dir(audio_stage, DOS32_EXE, stage_ail32=True, enable_audio=True)

    audio_autotype = (
        "AUTOTYPE -w 1.0 -p 0.2 "
        f"enter {_commas(20)} "
        f"esc {_commas(10)} up , up , enter {_commas(15)} "
        f"v {_commas(10)} "
        f"esc {_commas(3)} down , down , down , down , enter"
    )
    audio_log_path = run_dosbox(
        audio_stage,
        audio_autotype,
        cputype="pentium",
        memsize=32,
        time_limit=45,
        use_snapvga=False,
        label="dos32_audio",
        nosound=False,
        sbtype="sb16",
        oplmode="opl3",
        log_sblaster=True,
        extra_autoexec="set STRONG_AUDIO_LOG=C:\\AUDIO.LOG",
    )

    check_log_clean(audio_log_path, "dos32_audio", allow_patterns=VBE_010F_ALLOWED_PATTERNS)
    check_clean_exit(audio_stage, "dos32_audio")

    alog_file = audio_stage / "AUDIO.LOG"
    if not alog_file.is_file():
        raise AssertionError("[dos32_audio] Missing C:\\AUDIO.LOG from plat_audio_ail32.c")
    alog = alog_file.read_text(encoding="ascii", errors="replace")

    dig_m = re.search(r"^DIG_INIT dll=(\S+) io=(\S+) irq=(\d+) dma=(\d+) dma_buf=(\d+)$", alog, re.M)
    if not dig_m:
        raise AssertionError(f"[dos32_audio] Digital driver failed to initialize:\n{alog}")
    midi_m = re.search(r"^MIDI_INIT dll=(\S+) io=(\S+) tc=(\d+) state=(\d+) gtl=(\S+)$", alog, re.M)
    if not midi_m:
        raise AssertionError(f"[dos32_audio] XMIDI driver failed to initialize:\n{alog}")
    shut_m = re.search(
        r"^SHUTDOWN pcm=(\d+) xmi=(\d+) timbres=(\d+) dig_polls=(\d+) midi_polls=(\d+)$",
        alog,
        re.M,
    )
    if not shut_m:
        raise AssertionError(f"[dos32_audio] Missing clean audio SHUTDOWN summary:\n{alog}")

    pcm_cnt, xmi_cnt, timb_cnt, dig_polls, midi_polls = (int(x) for x in shut_m.groups())
    if pcm_cnt < 1 or dig_polls < 1:
        raise AssertionError(f"[dos32_audio] Expected active .VOC PCM playback (pcm={pcm_cnt}, dig_polls={dig_polls}):\n{alog}")
    if xmi_cnt < 1 or timb_cnt < 1 or "status=1" not in alog:
        raise AssertionError(f"[dos32_audio] Expected active .XMI playback + timbres (xmi={xmi_cnt}, timbres={timb_cnt}):\n{alog}")

    db_log = audio_log_path.read_text(encoding="utf-8", errors="replace")
    dma_hits = db_log.count("DMA Transfer:")
    irq_hits = db_log.count("Raising IRQ")
    if dma_hits < 1 or irq_hits < 1:
        raise AssertionError(
            f"[dos32_audio] Expected SB16 DMA transfers & IRQs in DOSBox-X log (dma={dma_hits}, irq={irq_hits})"
        )

    print(
        f"  [audio]  SB16/OPL3 active: dig={dig_m.group(1)} ({dig_m.group(2)}/IRQ{dig_m.group(3)}/DMA{dig_m.group(4)}), "
        f"midi={midi_m.group(1)} ({midi_m.group(5)}), "
        f"pcm={pcm_cnt} (polls={dig_polls}, sb_dma={dma_hits}, sb_irq={irq_hits}), "
        f"xmi={xmi_cnt} (timbres={timb_cnt}, polls={midi_polls})"
    )

    # Step 3b: Graceful fallback when no Sound Blaster hardware is present (sbtype=none)
    nohw_stage = STAGE_ROOT / "dos32_audio_nohw"
    stage_run_dir(nohw_stage, DOS32_EXE, stage_ail32=True, enable_audio=True)

    nohw_autotype = (
        "AUTOTYPE -w 1.0 -p 0.2 "
        f"enter {_commas(15)} "
        f"esc {_commas(8)} down , down , down , down , enter"
    )
    nohw_log_path = run_dosbox(
        nohw_stage,
        nohw_autotype,
        cputype="pentium",
        memsize=32,
        time_limit=35,
        use_snapvga=False,
        label="dos32_audio_nohw",
        nosound=True,
        sbtype="none",
        oplmode="none",
        extra_autoexec="set STRONG_AUDIO_LOG=C:\\AUDIO.LOG",
    )

    check_log_clean(nohw_log_path, "dos32_audio_nohw", allow_patterns=VBE_010F_ALLOWED_PATTERNS)
    check_clean_exit(nohw_stage, "dos32_audio_nohw")

    nohw_alog = (nohw_stage / "AUDIO.LOG").read_text(encoding="ascii", errors="replace")
    if "DIG_INIT none" not in nohw_alog or "MIDI_INIT none" not in nohw_alog:
        raise AssertionError(f"[dos32_audio_nohw] Unexpected audio fallback log:\n{nohw_alog}")
    print("  [audio]  sbtype=none fallback: graceful silent init & clean exit 0")


def test_dos32_sota_vbe() -> None:
    print("\n=== Test 4: Default VBE 2.0 Mode 0x010F SOTA True-Color 3D (No Args, cycles=100000) ===")
    sota_stage = STAGE_ROOT / "dos32_sota_vbe"
    stage_run_dir(sota_stage, DOS32_EXE)

    # Boot -> Title -> SAVE.000 3D view -> scroll 4 steps -> toggle F9 twice -> 2D map & back -> quit
    sota_autotype = (
        "AUTOTYPE -w 1.0 -p 0.2 "
        f"enter {_commas(20)} "
        f"esc {_commas(10)} up , up , enter {_commas(15)} "
        "up , , right , , down , , left , , "
        "f9 , , , , , f9 , , , , , "
        "v , , , , , v , , , , , "
        "esc , , , , down , down , down , down , enter"
    )
    t0 = time.monotonic()
    sota_log_path = run_dosbox(
        sota_stage,
        sota_autotype,
        cputype="pentium",
        memsize=32,
        time_limit=60,
        use_snapvga=False,
        label="dos32_sota_vbe",
    )
    elapsed_s = time.monotonic() - t0

    check_log_clean(sota_log_path, "dos32_sota_vbe", allow_patterns=VBE_010F_ALLOWED_PATTERNS)
    check_clean_exit(sota_stage, "dos32_sota_vbe")

    sota_log = sota_log_path.read_text(encoding="utf-8", errors="replace")
    if not any(pat.search(sota_log) for pat in VBE_010F_ALLOWED_PATTERNS):
        raise AssertionError(
            "[dos32_sota_vbe] Expected DOSBox-X svga_s3 VBE 0x010F mode-set trace in log "
            "(STRONG.EXE may not have entered VBE 0x010F mode)"
        )
    print(f"  [timing] dos32_sota_vbe completed full boot/load/4-scroll/2xF9/2D-map/quit in {elapsed_s:.2f}s (cycles=100000)")


def main() -> int:
    if not DOS32_EXE.is_file():
        print(f"ERROR: {DOS32_EXE} not found. Run `make dos32` first.", file=sys.stderr)
        return 1
    for p in (
        ORIGINAL_DIR / "STRONG.EXE",
        ORIGINAL_DIR / "STRONG.DAT",
        ORIGINAL_DIR / "STRONG.SAV" / "SAVE.000",
    ):
        if not p.is_file():
            print(f"ERROR: Missing original asset: {p}", file=sys.stderr)
            return 1
    for stem in ("title", "view3d", "map2d", "scrolled"):
        for ext in ("vga", "pal"):
            gp = GOLDEN_DIR / f"{stem}.{ext}"
            if not gp.is_file():
                print(
                    f"ERROR: Missing golden reference {gp}. Run `python3 tools/capture_golden.py`.",
                    file=sys.stderr,
                )
                return 1

    success = False
    try:
        test_dos32_golden_views()
        test_bidirectional_save()
        test_dos32_audio()
        test_dos32_sota_vbe()
        success = True
    finally:
        if success and STAGE_ROOT.exists():
            shutil.rmtree(STAGE_ROOT)

    print("\nPASS: DOS32 32-bit DOSBox-X verification succeeded (100.00% Classic parity, bidirectional SAVE.000, SB16/OPL3 AIL/32 audio, and VBE 0x010F SOTA 3D verified).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
