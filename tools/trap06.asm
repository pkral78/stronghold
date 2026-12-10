; Tiny INT 06h (#UD Invalid Opcode) crash-capture TSR for Stronghold debugging.
; Writes C:\CRASH.BIN (160 bytes) on INT 06h with faulting CS:IP, registers,
; 16 code bytes at fault CS:IP, 32 bytes around caller [SS:SP]-16..+16,
; 32 stack words, and active PSP segment, then exits cleanly.
bits 16
org 0x100

start:
    jmp install

old06_off dw 0
old06_seg dw 0
in_trap   db 0
fname     db 'C:\CRASH.BIN', 0
msg       db 13, 10, 'STRONGHOLD INT 06h (#UD) captured to CRASH.BIN', 13, 10, '$'

; Binary layout written to CRASH.BIN (160 bytes):
;   +00: ax, bx, cx, dx, si, di, bp, ds, es       (18 bytes)
;   +18: fault_ip, fault_cs, fault_flags          (6 bytes)
;   +24: orig_sp, orig_ss, cur_psp                (6 bytes)
;   +30: pad                                      (2 bytes)
;   +32: 16 bytes at fault_cs:fault_ip            (16 bytes)
;   +48: 32 bytes at caller_cs:(caller_ip - 16)   (32 bytes)
;   +80: 40 words (80 bytes) from orig_ss:orig_sp (80 bytes)
; Total = 160 bytes
dump_buf:
    times 160 db 0

new06:
    cli
    cmp byte [cs:in_trap], 0
    je .capture
    mov ax, 0x4CFF
    int 0x21

.capture:
    mov byte [cs:in_trap], 1
    mov [cs:dump_buf+0],  ax
    mov [cs:dump_buf+2],  bx
    mov [cs:dump_buf+4],  cx
    mov [cs:dump_buf+6],  dx
    mov [cs:dump_buf+8],  si
    mov [cs:dump_buf+10], di
    mov [cs:dump_buf+12], bp
    mov [cs:dump_buf+14], ds
    mov [cs:dump_buf+16], es

    ; Read IRET frame [ss:sp]: IP, CS, FLAGS
    mov bp, sp
    mov ax, [ss:bp+0]
    mov [cs:dump_buf+18], ax    ; fault_ip
    mov bx, [ss:bp+2]
    mov [cs:dump_buf+20], bx    ; fault_cs
    mov cx, [ss:bp+4]
    mov [cs:dump_buf+22], cx    ; fault_flags
    lea dx, [bp+6]
    mov [cs:dump_buf+24], dx    ; orig_sp
    mov ax, ss
    mov [cs:dump_buf+26], ax    ; orig_ss

    ; Copy 16 code bytes at fault_cs:fault_ip
    cld
    push cs
    pop es
    mov di, dump_buf + 32
    mov ds, bx                  ; fault_cs
    mov si, [cs:dump_buf+18]    ; fault_ip
    mov cx, 16
    rep movsb

    ; Copy 80 stack bytes from orig_ss:orig_sp
    mov ds, [cs:dump_buf+26]    ; orig_ss
    mov si, [cs:dump_buf+24]    ; orig_sp
    mov di, dump_buf + 80
    mov cx, 40
    rep movsw

    ; Copy 32 caller bytes at [orig_ss:orig_sp] (caller_cs : caller_ip - 16)
    mov si, [cs:dump_buf+80]    ; caller_ip = stack[0]
    sub si, 16
    mov ds, [cs:dump_buf+82]    ; caller_cs = stack[1]
    mov di, dump_buf + 48
    mov cx, 32
    rep movsb

    ; Switch to a safe local stack inside TSR
    push cs
    pop ss
    mov sp, trap_stack_top
    sti

    ; Query active PSP segment (INT 21h AH=62h)
    mov ah, 0x62
    int 0x21
    mov [cs:dump_buf+28], bx    ; cur_psp

    ; Switch to 80x25 text mode so message is visible
    mov ax, 0x0003
    int 0x10

    ; Write C:\CRASH.BIN
    push cs
    pop ds
    mov dx, fname
    xor cx, cx
    mov ah, 0x3C
    int 0x21
    jc .print
    mov bx, ax
    mov dx, dump_buf
    mov cx, 160
    mov ah, 0x40
    int 0x21
    mov ah, 0x3E
    int 0x21

.print:
    mov dx, msg
    mov ah, 0x09
    int 0x21

    mov ax, 0x4C06
    int 0x21

    times 128 db 0
trap_stack_top:

tsr_end:

install:
    mov ax, 0x3506
    int 0x21
    mov [old06_off], bx
    mov [old06_seg], es
    mov dx, new06
    mov ax, 0x2506
    int 0x21
    mov dx, tsr_end
    add dx, 15
    shr dx, 4
    mov ax, 0x3100
    int 0x21
