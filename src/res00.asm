; Resident seg[0] game hardware drivers (0000:0264..0802, 1439 bytes)
;   - Sound driver far-call wrapper (026c, 0295)
;   - XMS Extended Memory driver via INT 2Fh (02c9..04a7)
;   - EMS Expanded Memory driver via INT 67h (04b3..06f1)
;   - 6-byte additive lagged-Fibonacci PRNG (06f8..076d)
;   - DOS INT 24h critical error handler (0776..0802)

        .286
        .MODEL LARGE
        LOCALS  @@

        PUBLIC  _snd_drv_init
        PUBLIC  _snd_drv_free
        PUBLIC  _xms_init
        PUBLIC  _xms_copy_from
        PUBLIC  _xms_copy_to
        PUBLIC  _xms_free
        PUBLIC  _xms_resize
        PUBLIC  _ems_init
        PUBLIC  _ems_init_alt
        PUBLIC  _ems_copy_from
        PUBLIC  _ems_copy_to
        PUBLIC  _ems_free
        PUBLIC  _ems_resize
        PUBLIC  _rng_next_byte
        PUBLIC  _rng_seed
        PUBLIC  _criterr_init
        PUBLIC  _criterr_restore

        .CODE

; ---------------------------------------------------------------------------
; Sound driver call stubs (0264..02b0)
; ---------------------------------------------------------------------------
snd_init_off    dw  0200h
snd_init_seg    dw  0
snd_free_off    dw  0203h
snd_free_seg    dw  0

_snd_drv_init PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, [bp+6]
        mov     es, ax
        sub     ax, 10h
        mov     cs:snd_init_seg, ax
        call    dword ptr cs:snd_init_off
        or      ax, ax
        jz      @@ok
        xor     ax, ax
        jmp     short @@done
@@ok:
        mov     ax, 1
@@done:
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_snd_drv_init ENDP

_snd_drv_free PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, [bp+6]
        sub     ax, 10h
        mov     cs:snd_free_seg, ax
        call    dword ptr cs:snd_free_off
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_snd_drv_free ENDP

; ---------------------------------------------------------------------------
; XMS Extended Memory driver (02b1..04a7)
; ---------------------------------------------------------------------------
xms_entry_off   dw  0
xms_entry_seg   dw  0
xms_kb_alloc    dw  0
xms_handle      dw  0
; 16-byte XMS Extended Memory Move Structure (EMM)
xms_len_lo      dw  0
xms_len_hi      dw  0
xms_src_hdl     dw  0
xms_src_off_lo  dw  0
xms_src_off_hi  dw  0
xms_dst_hdl     dw  0
xms_dst_off_lo  dw  0
xms_dst_off_hi  dw  0

_xms_init PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    es
        push    di
        mov     ax, cs
        mov     ds, ax
        mov     ax, 4300h
        int     2Fh
        cmp     al, 80h
        jne     @@fail
        mov     ax, 4310h
        int     2Fh
        mov     cs:xms_entry_off, bx
        mov     cs:xms_entry_seg, es
        mov     ah, 8
        call    dword ptr cs:xms_entry_off
        mov     cs:xms_kb_alloc, ax
        or      ax, ax
        jz      @@fail
        mov     dx, ax
        mov     ah, 9
        call    dword ptr cs:xms_entry_off
        or      ax, ax
        jz      @@fail
        mov     cs:xms_handle, dx
        mov     ax, cs:xms_kb_alloc
        mov     cl, 0Ah
        shl     ax, cl
        mov     dx, cs:xms_kb_alloc
        mov     cl, 6
        shr     dx, cl
        pop     di
        pop     es
        pop     ds
        pop     bp
        retf
@@fail:
        xor     ax, ax
        xor     dx, dx
        mov     cs:xms_kb_alloc, ax
        pop     di
        pop     es
        pop     ds
        pop     bp
        retf
_xms_init ENDP

_xms_copy_from PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    si
        push    es
        push    di
        mov     ax, cs
        mov     ds, ax
        mov     ax, cs:xms_handle
        mov     cs:xms_src_hdl, ax
        mov     ax, [bp+0Ah]
        mov     dx, [bp+0Ch]
        mov     cs:xms_src_off_lo, ax
        mov     cs:xms_src_off_hi, dx
        mov     cs:xms_dst_hdl, 0
        mov     ax, [bp+6]
        mov     dx, [bp+8]
        mov     cs:xms_dst_off_lo, ax
        mov     cs:xms_dst_off_hi, dx
        mov     si, offset xms_len_lo
        mov     ax, [bp+0Eh]
        mov     dx, [bp+10h]
        test    al, 1
        jz      @@even
        mov     cs:xms_len_lo, 2
        mov     cs:xms_len_hi, 0
        mov     ah, 0Bh
        call    dword ptr cs:xms_entry_off
        add     cs:xms_src_off_lo, 1
        adc     cs:xms_src_off_hi, 0
        inc     cs:xms_dst_off_lo
        mov     ax, [bp+0Eh]
        mov     dx, [bp+10h]
        sub     ax, 1
        sbb     dx, 0
        jnz     @@even
        or      ax, ax
        jz      @@done
@@even:
        mov     cs:xms_len_lo, ax
        mov     cs:xms_len_hi, dx
        mov     ah, 0Bh
        call    dword ptr cs:xms_entry_off
@@done:
        pop     di
        pop     es
        pop     si
        pop     ds
        pop     bp
        retf
_xms_copy_from ENDP

_xms_copy_to PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    si
        push    es
        push    di
        mov     ax, cs
        mov     ds, ax
        mov     cs:xms_src_hdl, 0
        mov     ax, [bp+0Ah]
        mov     dx, [bp+0Ch]
        mov     cs:xms_src_off_lo, ax
        mov     cs:xms_src_off_hi, dx
        mov     ax, cs:xms_handle
        mov     cs:xms_dst_hdl, ax
        mov     ax, [bp+6]
        mov     dx, [bp+8]
        mov     cs:xms_dst_off_lo, ax
        mov     cs:xms_dst_off_hi, dx
        mov     si, offset xms_len_lo
        mov     ax, [bp+0Eh]
        mov     dx, [bp+10h]
        test    al, 1
        jz      @@even
        mov     cs:xms_len_lo, 2
        mov     cs:xms_len_hi, 0
        mov     ah, 0Bh
        call    dword ptr cs:xms_entry_off
        inc     cs:xms_src_off_lo
        add     cs:xms_dst_off_lo, 1
        adc     cs:xms_dst_off_hi, 0
        mov     ax, [bp+0Eh]
        mov     dx, [bp+10h]
        sub     ax, 1
        sbb     dx, 0
@@even:
        mov     cs:xms_len_lo, ax
        mov     cs:xms_len_hi, dx
        mov     ah, 0Bh
        call    dword ptr cs:xms_entry_off
        pop     di
        pop     es
        pop     si
        pop     ds
        pop     bp
        retf
_xms_copy_to ENDP

_xms_free PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    es
        push    di
        mov     ax, cs
        mov     ds, ax
        mov     ax, cs:xms_kb_alloc
        or      ax, ax
        jz      @@done
        mov     ah, 0Ah
        mov     dx, cs:xms_handle
        call    dword ptr cs:xms_entry_off
@@done:
        pop     di
        pop     es
        pop     ds
        pop     bp
        retf
_xms_free ENDP

_xms_resize PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    es
        push    di
        mov     ax, cs
        mov     ds, ax
        mov     bx, [bp+6]
        add     bx, 03FFh
        mov     dx, [bp+8]
        adc     dx, 0
        mov     cx, 0Ah
@@shr_loop:
        shr     dx, 1
        rcr     bx, 1
        loop    @@shr_loop
        mov     cs:xms_kb_alloc, bx
        mov     ah, 0Fh
        mov     dx, cs:xms_handle
        call    dword ptr cs:xms_entry_off
        pop     di
        pop     es
        pop     ds
        pop     bp
        retf
_xms_resize ENDP

; ---------------------------------------------------------------------------
; EMS Expanded Memory driver (04a8..06f1)
; ---------------------------------------------------------------------------
ems_dev_name    db  'EMMXXXX0', 0
ems_handle      dw  0

_ems_init PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        mov     dx, cs
        mov     ds, dx
        mov     dx, offset ems_dev_name
        mov     ax, 3D00h
        int     21h
        jc      @@fail
        mov     bx, ax
        mov     ax, 4400h
        int     21h
        jc      @@close_fail
        and     dx, 80h
        jz      @@close_fail
        mov     ax, 4407h
        int     21h
        jc      @@close_fail
        or      al, al
        jz      @@close_fail
        mov     ah, 3Eh
        int     21h
        jc      @@fail
        mov     ah, 40h
        int     67h
        or      ah, ah
        jnz     @@fail
        mov     ah, 46h
        int     67h
        or      ah, ah
        jnz     @@fail
        cmp     al, 40h
        jc      @@fail
        mov     ah, 42h
        int     67h
        or      ah, ah
        jnz     @@fail
        or      bx, bx
        jz      @@fail
        mov     ah, 43h
        int     67h
        or      ah, ah
        jnz     @@fail
        mov     cs:ems_handle, dx
        mov     ax, bx
        xor     dx, dx
        mov     cx, 0Eh
@@shl_loop:
        shl     ax, 1
        rcl     dx, 1
        loop    @@shl_loop
        jmp     short @@exit
@@close_fail:
        mov     ah, 3Eh
        int     21h
@@fail:
        xor     ax, ax
        xor     dx, dx
@@exit:
        pop     ds
        pop     di
        pop     si
        mov     sp, bp
        pop     bp
        retf
_ems_init ENDP

_ems_init_alt PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        mov     dx, cs
        mov     ds, dx
        mov     dx, offset ems_dev_name
        mov     ax, 3D00h
        int     21h
        jc      @@fail
        mov     bx, ax
        mov     ax, 4400h
        int     21h
        jc      @@close_fail
        and     dx, 80h
        jz      @@close_fail
        mov     ax, 4407h
        int     21h
        jc      @@close_fail
        or      al, al
        jz      @@close_fail
        mov     ah, 3Eh
        int     21h
        jc      @@fail
        mov     ah, 40h
        int     67h
        or      ah, ah
        jnz     @@fail
        mov     ah, 46h
        int     67h
        or      ah, ah
        jnz     @@fail
        cmp     al, 40h
        jc      @@fail
        mov     ah, 42h
        int     67h
        or      ah, ah
        jnz     @@fail
        or      bx, bx
        jz      @@fail
        mov     ah, 43h
        push    bx
        int     67h
        pop     bx
        or      ah, ah
        jnz     @@fail
        mov     cs:ems_handle, dx
        mov     ax, bx
        xor     dx, dx
        mov     cx, 0Eh
@@shl_loop:
        shl     ax, 1
        rcl     dx, 1
        loop    @@shl_loop
        jmp     short @@exit
@@close_fail:
        mov     ah, 3Eh
        int     21h
@@fail:
        xor     ax, ax
        xor     dx, dx
@@exit:
        pop     ds
        pop     di
        pop     si
        mov     sp, bp
        pop     bp
        retf
_ems_init_alt ENDP

; 18-byte EMS Move Region Structure (INT 67h AX=5700h)
ems_len_lo      dw  0
ems_len_hi      dw  0
ems_src_type    db  0
ems_src_hdl     dw  0
ems_src_off     dw  0
ems_src_seg     dw  0
ems_dst_type    db  0
ems_dst_hdl     dw  0
ems_dst_off     dw  0
ems_dst_seg     dw  0

_ems_copy_from PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    si
        push    es
        push    di
        mov     ax, cs
        mov     ds, ax
        mov     cs:ems_src_type, 1
        mov     ax, cs:ems_handle
        mov     cs:ems_src_hdl, ax
        mov     ax, [bp+0Ah]
        mov     dx, [bp+0Ch]
        shl     ax, 1
        rcl     dx, 1
        shl     ax, 1
        rcl     dx, 1
        mov     cl, 2
        shr     ax, cl
        mov     cs:ems_src_off, ax
        mov     cs:ems_src_seg, dx
        mov     cs:ems_dst_type, 0
        mov     cs:ems_dst_hdl, 0
        mov     ax, [bp+6]
        mov     dx, [bp+8]
        mov     cs:ems_dst_off, ax
        mov     cs:ems_dst_seg, dx
        mov     si, offset ems_len_lo
        mov     ax, [bp+0Eh]
        mov     dx, [bp+10h]
        mov     cs:ems_len_lo, ax
        mov     cs:ems_len_hi, dx
        mov     ax, 5700h
        int     67h
        pop     di
        pop     es
        pop     si
        pop     ds
        pop     bp
        retf
_ems_copy_from ENDP

_ems_copy_to PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    si
        push    es
        push    di
        mov     ax, cs
        mov     ds, ax
        mov     cs:ems_src_type, 0
        mov     cs:ems_src_hdl, 0
        mov     ax, [bp+0Ah]
        mov     dx, [bp+0Ch]
        mov     cs:ems_src_off, ax
        mov     cs:ems_src_seg, dx
        mov     cs:ems_dst_type, 1
        mov     ax, cs:ems_handle
        mov     cs:ems_dst_hdl, ax
        mov     ax, [bp+6]
        mov     dx, [bp+8]
        shl     ax, 1
        rcl     dx, 1
        shl     ax, 1
        rcl     dx, 1
        mov     cl, 2
        shr     ax, cl
        mov     cs:ems_dst_off, ax
        mov     cs:ems_dst_seg, dx
        mov     si, offset ems_len_lo
        mov     ax, [bp+0Eh]
        mov     dx, [bp+10h]
        mov     cs:ems_len_lo, ax
        mov     cs:ems_len_hi, dx
        mov     ax, 5700h
        int     67h
        pop     di
        pop     es
        pop     si
        pop     ds
        pop     bp
        retf
_ems_copy_to ENDP

_ems_free PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    si
        push    es
        push    di
        mov     dx, cs
        mov     ds, dx
        mov     dx, cs:ems_handle
        or      dx, dx
        jz      @@done
        mov     ah, 45h
        int     67h
        mov     cs:ems_handle, 0
@@done:
        pop     di
        pop     es
        pop     si
        pop     ds
        pop     bp
        retf
_ems_free ENDP

_ems_resize PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    es
        push    di
        mov     ax, cs
        mov     ds, ax
        mov     ax, [bp+6]
        mov     dx, [bp+8]
        add     ax, 3FFFh
        adc     dx, 0
        shl     ax, 1
        rcl     dx, 1
        shl     ax, 1
        rcl     dx, 1
        mov     bx, dx
        mov     ah, 51h
        mov     dx, cs:ems_handle
        int     67h
        pop     di
        pop     es
        pop     ds
        pop     bp
        retf
_ems_resize ENDP

; ---------------------------------------------------------------------------
; Lagged-Fibonacci PRNG (06f2..076d)
; ---------------------------------------------------------------------------
rng_state       db  6 dup (0)

_rng_next_byte PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    es
        push    ds
        push    cx
        stc
        mov     al, cs:rng_state[1]
        adc     al, cs:rng_state[4]
        adc     al, cs:rng_state[5]
        mov     cs:rng_state[0], al
        std
        mov     cx, 5
        mov     ax, cs
        mov     es, ax
        mov     ds, ax
        mov     si, offset rng_state + 4
        mov     di, si
        inc     di
        rep     movsb
        cld
        mov     al, cs:rng_state[0]
        pop     cx
        pop     ds
        pop     es
        pop     di
        pop     si
        pop     bp
        retf
_rng_next_byte ENDP

_rng_seed PROC FAR
        push    bp
        mov     bp, sp
        mov     al, [bp+6]
        xor     al, 55h
        mov     cs:rng_state[1], al
        xor     al, 55h
        mov     al, [bp+7]
        xor     al, 55h
        mov     cs:rng_state[2], al
        mov     al, [bp+8]
        xor     al, 55h
        mov     cs:rng_state[3], al
        mov     al, [bp+9]
        xor     al, 55h
        mov     cs:rng_state[4], al
        xor     al, al
        mov     cs:rng_state[0], al
        mov     cs:rng_state[5], al
        mov     cx, 0C8h
@@warm:
        push    cs
        call    near ptr _rng_next_byte
        loop    @@warm
        pop     bp
        retf
_rng_seed ENDP

; ---------------------------------------------------------------------------
; DOS INT 24h Critical Error Handler (076e..0802)
; ---------------------------------------------------------------------------
crit_retries    dw  0
crit_last_err   dw  0
old_int24_off   dw  0
old_int24_seg   dw  0

_criterr_init PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    es
        mov     ax, 3524h
        int     21h
        mov     cs:old_int24_off, bx
        mov     cs:old_int24_seg, es
        mov     ax, cs
        mov     ds, ax
        mov     dx, offset criterr_isr
        mov     ax, 2524h
        int     21h
        mov     cs:crit_last_err, 0
        mov     byte ptr cs:crit_retries, 5
        pop     es
        pop     ds
        pop     bp
        retf
_criterr_init ENDP

criterr_isr PROC FAR
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        push    ds
        push    es
        mov     ah, 59h
        xor     bx, bx
        int     21h
        pop     es
        pop     ds
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        mov     cs:crit_last_err, ax
        cmp     ax, 20h
        je      @@fail_op
        cmp     byte ptr cs:crit_retries, 0
        je      @@chain
        cmp     ax, 37h
        jne     @@chain
        dec     byte ptr cs:crit_retries
        pop     ax
        mov     al, 1
        iret
@@fail_op:
        pop     ax
        mov     al, 3
        iret
@@chain:
        pop     ax
        jmp     dword ptr cs:old_int24_off
criterr_isr ENDP

_criterr_restore PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    es
        mov     ds, cs:old_int24_seg
        mov     dx, cs:old_int24_off
        mov     ax, 2524h
        int     21h
        mov     ax, cs:crit_last_err
        pop     es
        pop     ds
        pop     bp
        retf
_criterr_restore ENDP

        END
