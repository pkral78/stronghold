; Stronghold (1993, SSI) - OVR_00 (3094 bytes, 58 exported functions, 0 relocations)
; Low-level BIOS / VGA Mode 13h / Mouse / LBM / Audio driver primitives.
; Reconstructed TASM 3.1 source verified against original/STRONG.EXE.

        .286
        .MODEL LARGE
        LOCALS @@

        PUBLIC  _ovr00_fn_0000
        PUBLIC  _ovr00_norm_ptr
        PUBLIC  _ovr00_fn_0016
        PUBLIC  _ovr00_set_video_mode
        PUBLIC  _ovr00_fn_0030
        PUBLIC  _ovr00_wait_key
        PUBLIC  _ovr00_fn_0039
        PUBLIC  _ovr00_kbhit
        PUBLIC  _ovr00_fn_004a
        PUBLIC  _ovr00_mouse_buttons
        PUBLIC  _ovr00_fn_005d
        PUBLIC  _ovr00_vga_blit_rect
        PUBLIC  _ovr00_fn_00aa
        PUBLIC  _ovr00_planar_to_chunky
        PUBLIC  _ovr00_lbm_planar_to_chunky
        PUBLIC  _ovr00_fn_00eb
        PUBLIC  _ovr00_bswap32
        PUBLIC  _ovr00_fn_00fc
        PUBLIC  _ovr00_bswap16
        PUBLIC  _ovr00_fn_0107
        PUBLIC  _ovr00_fn_014b
        PUBLIC  _ovr00_fn_017a
        PUBLIC  _ovr00_mouse_shutdown
        PUBLIC  _ovr00_fn_0190
        PUBLIC  _ovr00_mouse_status
        PUBLIC  _ovr00_fn_01a7
        PUBLIC  _ovr00_mouse_set_pos
        PUBLIC  _ovr00_fn_01bf
        PUBLIC  _ovr00_fn_01df
        PUBLIC  _ovr00_set_palette
        PUBLIC  _ovr00_fn_0203
        PUBLIC  _ovr00_fn_0241
        PUBLIC  _ovr00_fn_0292
        PUBLIC  _ovr00_replace_color
        PUBLIC  _ovr00_fn_02b5
        PUBLIC  _ovr00_fn_02fe
        PUBLIC  _ovr00_fn_032d
        PUBLIC  _ovr00_fn_03b6
        PUBLIC  _ovr00_fn_03fc
        PUBLIC  _ovr00_fn_044e
        PUBLIC  _ovr00_fn_04b7
        PUBLIC  _ovr00_draw_line_raw
        PUBLIC  _ovr00_fn_05a9
        PUBLIC  _ovr00_fn_05e5
        PUBLIC  _ovr00_fill_rect
        PUBLIC  _ovr00_fn_0652
        PUBLIC  _ovr00_fn_0687
        PUBLIC  _ovr00_fn_06bf
        PUBLIC  _ovr00_dig_status
        PUBLIC  _ovr00_fn_06d1
        PUBLIC  _ovr00_dig_play
        PUBLIC  _ovr00_fn_06e6
        PUBLIC  _ovr00_fn_06fb
        PUBLIC  _ovr00_dig_stop
        PUBLIC  _ovr00_fn_070d
        PUBLIC  _ovr00_dig_post_audio
        PUBLIC  _ovr00_fn_071e
        PUBLIC  _ovr00_dig_installed
        PUBLIC  _ovr00_fn_075f
        PUBLIC  _ovr00_midi_play_seq
        PUBLIC  _ovr00_fn_0774
        PUBLIC  _ovr00_fn_078c
        PUBLIC  _ovr00_midi_register_xmi
        PUBLIC  _ovr00_fn_07aa
        PUBLIC  _ovr00_sound_shutdown
        PUBLIC  _ovr00_fn_07bc
        PUBLIC  _ovr00_midi_status
        PUBLIC  _ovr00_fn_07ce
        PUBLIC  _ovr00_midi_installed
        PUBLIC  _ovr00_fn_07fb
        PUBLIC  _ovr00_midi_init_drv
        PUBLIC  _ovr00_fn_0819
        PUBLIC  _ovr00_dig_set_pan
        PUBLIC  _ovr00_fn_082e
        PUBLIC  _ovr00_midi_set_vol
        PUBLIC  _ovr00_fn_0846
        PUBLIC  _ovr00_fill_tri_fast
        PUBLIC  _ovr00_fn_09c9
        PUBLIC  _ovr00_hline_clip
        PUBLIC  _ovr00_fn_0a18
        PUBLIC  _ovr00_detect_cpu_speed
        PUBLIC  _ovr00_detect_windows
        PUBLIC  _ovr00_fn_0a24
        PUBLIC  _ovr00_fn_0a67
        PUBLIC  _ovr00_fn_0aac
        PUBLIC  _ovr00_fn_0af7
        PUBLIC  _ovr00_fn_0b4d
        PUBLIC  _ovr00_fn_0b8b
        PUBLIC  _ovr00_vga_wait_vsync
        PUBLIC  _ovr00_fn_0b94
        PUBLIC  _ovr00_fn_0bad
        PUBLIC  _ovr00_fn_0bc8
        PUBLIC  _ovr00_fn_0bde

        .CODE

; --- thunk[01] +0000 (_ovr00_norm_ptr) ---
_ovr00_norm_ptr LABEL FAR
_ovr00_fn_0000 PROC FAR
        push    bp
        mov     bp, sp
        mov     dx, [bp+8h]
        mov     ax, [bp+6h]
        mov     bx, ax
        mov     cl, 4h
        shr     bx, cl
        add     dx, bx
        and     ax, 0Fh
        pop     bp
        retf
_ovr00_fn_0000 ENDP

; --- thunk[03] +0016 (_ovr00_set_video_mode) ---
_ovr00_set_video_mode LABEL FAR
_ovr00_fn_0016 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        mov     ax, [bp+6h]
        int     10h
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_0016 ENDP

; --- thunk[11] +0030 (_ovr00_wait_key) ---
_ovr00_wait_key LABEL FAR
_ovr00_fn_0030 PROC FAR
        push    bp
        mov     bp, sp
        xor     ah, ah
        int     16h
        pop     bp
        retf
_ovr00_fn_0030 ENDP

; --- thunk[13] +0039 (_ovr00_kbhit) ---
_ovr00_kbhit LABEL FAR
_ovr00_fn_0039 PROC FAR
        push    bp
        mov     bp, sp
        mov     ah, 1h
        int     16h
        mov     ax, 0h
        jz      L_0048
        mov     ax, 1h
L_0048:
        pop     bp
        retf
_ovr00_fn_0039 ENDP

; --- thunk[00] +004a (_ovr00_mouse_buttons) ---
_ovr00_mouse_buttons LABEL FAR
_ovr00_fn_004a PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    di
        mov     ax, 3h
        int     33h
        mov     ax, bx
        and     ax, 7h
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_004a ENDP

; --- thunk[07] +005d (_ovr00_vga_blit_rect) ---
_ovr00_vga_blit_rect LABEL FAR
_ovr00_fn_005d PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    es
        push    ds
        mov     ax, [bp+8h]
        xchg    ah, al
        mov     si, ax
        shr     ax, 1
        shr     ax, 1
        add     si, ax
        add     si, [bp+6h]
        mov     di, si
        mov     cx, [bp+0Ch]
        sub     cx, [bp+8h]
        add     cx, 1h
        mov     bx, [bp+0Ah]
        sub     bx, [bp+6h]
        add     bx, 1h
        mov     dx, 140h
        sub     dx, bx
        mov     ax, [bp+0Eh]
        mov     ds, ax
        mov     ax, [bp+10h]
        mov     es, ax
        cld
L_0098:
        push    cx
        mov     cx, bx
        rep     movsb
        add     si, dx
        add     di, dx
        pop     cx
        loop    L_0098
        pop     ds
        pop     es
        pop     di
        pop     si
        pop     bp
        retf
_ovr00_fn_005d ENDP

; --- thunk[12] +00aa (_ovr00_lbm_planar_to_chunky) ---
_ovr00_lbm_planar_to_chunky LABEL FAR
_ovr00_planar_to_chunky LABEL FAR
_ovr00_fn_00aa PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    es
        push    ds
        cld
        lds     si, [bp+6h]
        les     di, [bp+0Ah]
        mov     ah, 1h
        mov     cl, [bp+10h]
        rol     ah, cl
        mov     cx, [bp+0Eh]
        mov     dh, 80h
        mov     bx, [bp+12h]
        mov     bp, si
L_00c9:
        mov     si, bp
        xor     al, al
        mov     dl, 1h
L_00cf:
        test    [si], dh
        jz      L_00d5
        or      al, dl
L_00d5:
        rol     dl, 1
        add     si, bx
        cmp     dl, ah
        jnz     L_00cf
        stosb
        ror     dh, 1
        jnc     L_00e3
        inc     bp
L_00e3:
        loop    L_00c9
        pop     ds
        pop     es
        pop     di
        pop     si
        pop     bp
        retf
_ovr00_fn_00aa ENDP

; --- thunk[10] +00eb (_ovr00_bswap32) ---
_ovr00_bswap32 LABEL FAR
_ovr00_fn_00eb PROC FAR
        push    bp
        mov     bp, sp
        mov     al, [bp+9h]
        mov     ah, [bp+8h]
        mov     dl, [bp+6h]
        mov     dh, [bp+7h]
        pop     bp
        retf
_ovr00_fn_00eb ENDP

; --- thunk[09] +00fc (_ovr00_bswap16) ---
_ovr00_bswap16 LABEL FAR
_ovr00_fn_00fc PROC FAR
        push    bp
        mov     bp, sp
        mov     al, [bp+7h]
        mov     ah, [bp+6h]
        pop     bp
        retf
_ovr00_fn_00fc ENDP

; --- thunk[06] +0107 ---
_ovr00_fn_0107 PROC FAR
        push    bp
        mov     bp, sp
        mov     bl, [bp+8h]
        mov     bh, [bp+6h]
        mov     dl, [bp+0Ah]
        xor     dh, dh
        add     dl, bh
        add     dl, bl
        adc     dh, 0h
        mov     cl, 7h
        shr     dx, cl
        cmp     dl, 2h
        jna     L_0127
        mov     dl, 2h
L_0127:
        mov     dh, dl
        mov     cl, 2h
        shl     dl, cl
        add     dl, dh
        add     dl, 0F4h
        sub     bl, bh
        sar     bl, cl
        add     bl, cl
        jns     L_013e
        xor     bl, bl
        jmp     short L_0145
L_013e:
        cmp     bl, 4h
        jna     L_0145
        mov     bl, 4h
L_0145:
        sub     dl, bl
        mov     al, dl
        pop     bp
        retf
_ovr00_fn_0107 ENDP

; --- thunk[05] +014b ---
_ovr00_fn_014b PROC FAR
        push    bp
        mov     bp, sp
        mov     bl, [bp+8h]
        mov     bh, [bp+6h]
        mov     dl, [bp+0Ah]
        xor     dh, dh
        add     dl, bh
        add     dl, bl
        adc     dh, 0h
        mov     cl, 7h
        shr     dx, cl
        cmp     dl, 2h
        jna     L_016b
        mov     dl, 2h
L_016b:
        mov     dh, dl
        mov     cl, 2h
        shl     dl, cl
        add     dl, dh
        add     dl, 0F2h
        mov     al, dl
        pop     bp
        retf
_ovr00_fn_014b ENDP

; --- thunk[04] +017a (_ovr00_mouse_shutdown) ---
_ovr00_mouse_shutdown LABEL FAR
_ovr00_fn_017a PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    es
        push    ds
        push    cs
        pop     es
        mov     ax, 0Ch
        xor     cx, cx
        int     33h
        pop     ds
        pop     es
        pop     di
        pop     si
        pop     bp
        retf
_ovr00_fn_017a ENDP

; --- thunk[02] +0190 ---
_ovr00_mouse_status LABEL FAR
_ovr00_fn_0190 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    di
        push    ds
        push    si
        mov     ax, 5h
        xor     bx, bx
        int     33h
        and     ax, 7h
        pop     si
        pop     ds
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_0190 ENDP

; --- thunk[08] +01a7 ---
_ovr00_mouse_set_pos LABEL FAR
_ovr00_fn_01a7 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    di
        push    ds
        push    si
        mov     ax, 4h
        mov     cx, [bp+6h]
        mov     dx, [bp+8h]
        int     33h
        pop     si
        pop     ds
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_01a7 ENDP

; --- thunk[50] +01bf ---
_ovr00_fn_01bf PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    ds
        mov     dx, 3C8h
        mov     al, [bp+0Ah]
        out     dx, al
        inc     dx
        mov     cx, [bp+0Ch]
        lds     si, [bp+6h]
        cld
L_01d3:
        lodsb
        out     dx, al
        lodsb
        out     dx, al
        lodsb
        out     dx, al
        loop    L_01d3
        pop     ds
        pop     si
        pop     bp
        retf
_ovr00_fn_01bf ENDP

; --- thunk[51] +01df ---
_ovr00_set_palette LABEL FAR
_ovr00_fn_01df PROC FAR
        push    bp
        mov     bp, sp
        push    cx
        push    dx
        push    si
        push    ds
        mov     dx, 3C8h
        mov     ax, 0h
        out     dx, al
        inc     dx
        mov     cx, 100h
        lds     si, [bp+6h]
        cld
L_01f5:
        lodsb
        out     dx, al
        lodsb
        out     dx, al
        lodsb
        out     dx, al
        loop    L_01f5
        pop     ds
        pop     si
        pop     dx
        pop     cx
        pop     bp
        retf
_ovr00_fn_01df ENDP

; --- thunk[55] +0203 ---
_ovr00_fn_0203 PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        push    es
        cld
        xor     ch, ch
        lds     si, [bp+6h]
        les     di, [bp+0Ah]
        mov     dx, [bp+0Eh]
        add     dx, di
L_0218:
        lodsb
        cmp     al, 80h
        jz      L_0218
        jnc     L_0228
        mov     cl, al
        add     cl, 1h
        rep     movsb
        jmp     short L_0232
L_0228:
        xor     al, 0FFh
        mov     cl, al
        add     cl, 2h
        lodsb
        rep     stosb
L_0232:
        cmp     di, dx
        jc      L_0218
        sub     si, [bp+6h]
        mov     ax, si
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        retf
_ovr00_fn_0203 ENDP

; --- thunk[54] +0241 ---
_ovr00_fn_0241 PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        push    es
        cld
        xor     ch, ch
        lds     si, [bp+6h]
        les     di, [bp+0Ah]
        mov     dx, [bp+0Eh]
        add     dx, di
L_0256:
        lodsb
        cmp     al, 80h
        jz      L_0256
        jnc     L_0271
        mov     cl, al
        add     cl, 1h
L_0262:
        lodsb
        or      al, al
        jz      L_026a
        mov     es:[di], al
L_026a:
        add     di, 1h
        loop    L_0262
        jmp     short L_0283
L_0271:
        xor     al, 0FFh
        mov     cl, al
        add     cl, 2h
        lodsb
        or      al, al
        jz      L_0281
        rep     stosb
        jmp     short L_0283
L_0281:
        add     di, cx
L_0283:
        cmp     di, dx
        jc      L_0256
        sub     si, [bp+6h]
        mov     ax, si
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        retf
_ovr00_fn_0241 ENDP

; --- thunk[47] +0292 ---
_ovr00_replace_color LABEL FAR
_ovr00_fn_0292 PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    ds
        cld
        lds     si, [bp+6h]
        mov     dl, [bp+0Ah]
        mov     dh, [bp+0Ch]
        mov     cx, 0FA00h
L_02a4:
        mov     al, [si]
        cmp     al, dl
        jnz     L_02ac
        mov     [si], dh
L_02ac:
        add     si, 1h
        loop    L_02a4
        pop     ds
        pop     si
        pop     bp
        retf
_ovr00_fn_0292 ENDP

; --- thunk[57] +02b5 ---
_ovr00_fn_02b5 PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        push    es
        lds     si, [bp+0Ah]
        mov     bx, [bp+10h]
        add     bx, si
        les     di, [bp+6h]
        mov     dx, [bp+12h]
        add     dx, di
        mov     cx, [bp+14h]
        mov     bp, [bp+0Eh]
L_02d2:
        cmp     di, dx
        jnc     L_02f8
        cmp     si, bx
        jnc     L_02f8
        test    cx, 1h
        jz      L_02f3
        or      bp, bp
        jz      L_02e9
        sub     bp, 1h
        jmp     short L_02f3
L_02e9:
        mov     al, [si]
        or      al, al
        jz      L_02f2
        mov     es:[di], al
L_02f2:
        inc     di
L_02f3:
        inc     si
        ror     cx, 1
        jmp     short L_02d2
L_02f8:
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        retf
_ovr00_fn_02b5 ENDP

; --- thunk[52] +02fe ---
_ovr00_fn_02fe PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    ds
        cld
        mov     dx, [bp+0Ah]
        cmp     dx, [bp+0Ch]
        jna     L_030f
        mov     dx, [bp+0Ch]
L_030f:
        lds     si, [bp+6h]
        mov     bx, si
        add     dx, si
        lodsb
        mov     ah, al
L_0319:
        cmp     si, dx
        jnc     L_0325
        lodsb
        cmp     ah, al
        jz      L_0319
        sub     si, 1h
L_0325:
        sub     si, bx
        mov     ax, si
        pop     ds
        pop     si
        pop     bp
        retf
_ovr00_fn_02fe ENDP

; --- thunk[49] +032d ---
_ovr00_fn_032d PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        push    es
        push    bp
        cld
        lds     si, [bp+6h]
        mov     bx, si
        mov     dx, [bp+0Eh]
        add     dx, si
        les     di, [bp+0Ah]
L_0343:
        mov     bp, si
        mov     cx, dx
        sub     cx, si
        cmp     cx, 80h
        jc      L_0352
        mov     cx, 80h
L_0352:
        add     cx, si
        mov     al, [si]
L_0356:
        inc     si
        cmp     si, cx
        jnc     L_035f
        cmp     al, [si]
        jz      L_0356
L_035f:
        sub     si, bp
        xchg    si, bp
        cmp     bp, 3h
        jc      L_038d
        cmp     bx, si
        jz      L_037b
        mov     cx, si
        sub     cx, bx
        mov     al, cl
        dec     al
        stosb
        mov     si, bx
        rep     movsb
        mov     bx, si
L_037b:
        mov     al, 1h
        sub     ax, bp
        stosb
        mov     al, [si]
        stosb
        add     si, bp
        mov     bx, si
        cmp     si, dx
        jc      L_0343
        jmp     short L_03aa
L_038d:
        inc     si
        mov     cx, si
        sub     cx, bx
        cmp     cl, 80h
        jnc     L_039b
        cmp     si, dx
        jc      L_0343
L_039b:
        mov     al, cl
        dec     al
        stosb
        mov     si, bx
        rep     movsb
        mov     bx, si
        cmp     si, dx
        jc      L_0343
L_03aa:
        mov     ax, di
        pop     bp
        sub     ax, [bp+0Ah]
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        retf
_ovr00_fn_032d ENDP

; --- thunk[53] +03b6 ---
_ovr00_fn_03b6 PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        push    es
        xor     ch, ch
        lds     si, [bp+6h]
        les     dx, [bp+0Ah]
        mov     di, [bp+0Eh]
        add     di, dx
        dec     di
L_03cc:
        cld
        lodsb
        cmp     al, 80h
        jz      L_03cc
        jnc     L_03e1
        mov     cl, al
        add     cl, 1h
L_03d9:
        cld
        lodsb
        std
        stosb
        loop    L_03d9
        jmp     short L_03ed
L_03e1:
        xor     al, 0FFh
        mov     cl, al
        add     cl, 2h
        cld
        lodsb
        std
        rep     stosb
L_03ed:
        cmp     di, dx
        jnc     L_03cc
        cld
        sub     si, [bp+6h]
        mov     ax, si
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        retf
_ovr00_fn_03b6 ENDP

; --- thunk[48] +03fc ---
_ovr00_fn_03fc PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        push    es
        xor     ch, ch
        lds     si, [bp+6h]
        les     dx, [bp+0Ah]
        mov     di, [bp+0Eh]
        add     di, dx
        dec     di
        cld
L_0412:
        lodsb
        cmp     al, 80h
        jz      L_0412
        jnc     L_042b
        mov     cl, al
        add     cl, 1h
L_041e:
        lodsb
        or      al, al
        jz      L_0426
        mov     es:[di], al
L_0426:
        dec     di
        loop    L_041e
        jmp     short L_043f
L_042b:
        xor     al, 0FFh
        mov     cl, al
        add     cl, 2h
        lodsb
        or      al, al
        jz      L_043d
        std
        rep     stosb
        cld
        jmp     short L_043f
L_043d:
        sub     di, cx
L_043f:
        cmp     di, dx
        jnc     L_0412
        sub     si, [bp+6h]
        mov     ax, si
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        retf
_ovr00_fn_03fc ENDP

; --- thunk[56] +044e ---
_ovr00_fn_044e PROC FAR
        cld
        push    bp
        mov     bp, sp
        push    di
        push    si
        push    ds
        push    es
        mov     cx, [bp+0Ah]
        les     di, [bp+6h]
        mov     dh, [bp+0Eh]
        lds     si, [bp+10h]
        xor     al, al
        mov     bl, [bp+0Ch]
        mov     bp, [bp+14h]
        or      bl, bl
        jz      L_0494
L_046e:
        mov     ah, es:[di]
        or      ah, ah
        jz      L_048f
        inc     bp
        and     bp, 0FFh
        mov     dl, ds:[bp+si]
        cmp     dl, dh
        jnc     L_048a
        xchg    bl, al
        stosb
        xchg    bl, al
        loop    L_046e
        jmp     short L_04b1
L_048a:
        stosb
        loop    L_046e
        jmp     short L_04b1
L_048f:
        inc     di
        loop    L_046e
        jmp     short L_04b1
L_0494:
        mov     al, es:[di]
        or      al, al
        jz      L_04ae
        mov     dl, ds:[bp+si]
        inc     bp
        and     bp, 0FFh
        cmp     dl, dh
        jc      L_04a9
        xor     al, al
L_04a9:
        stosb
        loop    L_0494
        jmp     short L_04b1
L_04ae:
        inc     di
        loop    L_0494
L_04b1:
        pop     es
        pop     ds
        pop     si
        pop     di
        pop     bp
        retf
_ovr00_fn_044e ENDP

; --- thunk[45] +04b7 ---
_ovr00_draw_line_raw LABEL FAR
_ovr00_fn_04b7 PROC FAR
        push    bp
        mov     bp, sp
        sub     sp, 6h
        push    es
        push    si
        push    di
        push    cx
        push    dx
        push    bx
        cld
        mov     si, 140h
        mov     cx, [bp+0Ah]
        sub     cx, [bp+6h]
        jz      L_0524
        jns     L_04e5
        neg     cx
        mov     bx, [bp+0Ah]
        xchg    bx, [bp+6h]
        mov     [bp+0Ah], bx
        mov     bx, [bp+0Ch]
        xchg    bx, [bp+8h]
        mov     [bp+0Ch], bx
L_04e5:
        mov     bx, [bp+0Ch]
        sub     bx, [bp+8h]
        jz      L_054b
        jns     L_04f3
        neg     bx
        neg     si
L_04f3:
        push    si
        mov     word ptr [bp-6h], offset L_0560
        cmp     bx, cx
        jng     L_0504
        mov     word ptr [bp-6h], offset L_0578
        xchg    bx, cx
L_0504:
        shl     bx, 1
        mov     [bp-2h], bx
        sub     bx, cx
        mov     si, bx
        sub     bx, cx
        mov     [bp-4h], bx
        push    cx
        mov     ax, [bp+8h]
        mov     bx, [bp+6h]
        call    near ptr L_0599
        mov     di, bx
        pop     cx
        inc     cx
        pop     bx
        jmp     word ptr [bp-6h]
L_0524:
        mov     ax, [bp+8h]
        mov     bx, [bp+0Ch]
        mov     cx, bx
        sub     cx, ax
        jnl     L_0534
        neg     cx
        mov     ax, bx
L_0534:
        inc     cx
        mov     bx, [bp+6h]
        push    cx
        call    near ptr L_0599
        pop     cx
        mov     di, bx
        dec     si
        mov     al, [bp+0Eh]
L_0543:
        stosb
        add     di, si
        loop    L_0543
        jmp     short L_058f
        nop
L_054b:
        push    cx
        mov     ax, [bp+8h]
        mov     bx, [bp+6h]
        call    near ptr L_0599
        mov     di, bx
        pop     cx
        inc     cx
        mov     al, [bp+0Eh]
        rep     stosb
        jmp     short L_058f
L_0560:
        mov     al, [bp+0Eh]
L_0563:
        stosb
        or      si, si
        jns     L_056f
        add     si, [bp-2h]
        loop    L_0563
        jmp     short L_058f
L_056f:
        add     si, [bp-4h]
        add     di, bx
        loop    L_0563
        jmp     short L_058f
L_0578:
        mov     al, [bp+0Eh]
L_057b:
        stosb
        add     di, bx
        or      si, si
        jns     L_058a
        add     si, [bp-2h]
        dec     di
        loop    L_057b
        jmp     short L_058f
L_058a:
        add     si, [bp-4h]
        loop    L_057b
L_058f:
        pop     bx
        pop     dx
        pop     cx
        pop     di
        pop     si
        pop     es
        mov     sp, bp
        pop     bp
        retf
L_0599:
        xchg    ah, al
        add     bx, ax
        shr     ax, 1
        shr     ax, 1
        add     bx, ax
        mov     ax, [bp+10h]
        mov     es, ax
        retn
_ovr00_fn_04b7 ENDP

; --- thunk[46] +05a9 ---
_ovr00_fn_05a9 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    di
        mov     ax, [bp+0Eh]
        mov     es, ax
        mov     ax, [bp+6h]
        cmp     ax, [bp+8h]
        jna     L_05c4
        mov     di, [bp+8h]
        mov     [bp+8h], ax
        mov     [bp+6h], di
L_05c4:
        mov     di, [bp+6h]
        mov     ax, [bp+0Ah]
        xchg    al, ah
        add     di, ax
        shr     ax, 1
        shr     ax, 1
        add     di, ax
        mov     cx, [bp+8h]
        sub     cx, [bp+6h]
        inc     cx
        mov     al, [bp+0Ch]
        cld
        rep     stosb
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_05a9 ENDP

; --- thunk[42] +05e5 ---
_ovr00_fill_rect LABEL FAR
_ovr00_fn_05e5 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    di
        push    ax
        push    cx
        push    bx
        push    dx
        mov     ax, [bp+10h]
        mov     es, ax
        mov     ax, [bp+6h]
        cmp     ax, [bp+0Ah]
        jna     L_0604
        mov     di, [bp+0Ah]
        mov     [bp+0Ah], ax
        mov     [bp+6h], di
L_0604:
        mov     ax, [bp+8h]
        cmp     ax, [bp+0Ch]
        jna     L_0615
        mov     di, [bp+0Ch]
        mov     [bp+0Ch], ax
        mov     [bp+8h], di
L_0615:
        mov     di, [bp+6h]
        mov     ax, [bp+8h]
        xchg    al, ah
        add     di, ax
        shr     ax, 1
        shr     ax, 1
        add     di, ax
        mov     cx, [bp+0Ch]
        sub     cx, [bp+8h]
        add     cx, 1h
        mov     bx, [bp+0Ah]
        sub     bx, [bp+6h]
        add     bx, 1h
        mov     dx, 140h
        sub     dx, bx
        cld
L_063d:
        push    cx
        mov     cx, bx
        mov     al, [bp+0Eh]
        rep     stosb
        add     di, dx
        pop     cx
        loop    L_063d
        pop     dx
        pop     bx
        pop     cx
        pop     ax
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_05e5 ENDP

; --- thunk[44] +0652 ---
_ovr00_fn_0652 PROC FAR
        push    bp
        cld
        mov     bp, sp
        push    es
        push    di
        mov     ax, [bp+0Eh]
        mov     es, ax
        mov     di, [bp+6h]
        mov     ah, [bp+8h]
        xor     al, al
        add     di, ax
        shr     ax, 1
        shr     ax, 1
        add     di, ax
        mov     al, [bp+0Ah]
        mov     ah, al
        stosw
        add     di, 13Eh
        stosb
        mov     al, [bp+0Ch]
        mov     ah, al
        stosb
        add     di, 13Eh
        stosw
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_0652 ENDP

; --- thunk[43] +0687 ---
_ovr00_fn_0687 PROC FAR
        push    bp
        cld
        mov     bp, sp
        push    es
        push    di
        mov     ax, [bp+0Eh]
        mov     es, ax
        mov     di, [bp+6h]
        mov     ah, [bp+8h]
        xor     al, al
        add     di, ax
        shr     ax, 1
        shr     ax, 1
        add     di, ax
        mov     al, [bp+0Ah]
        mov     ah, al
        stosw
        add     di, 13Fh
        stosb
        sub     di, 2h
        mov     al, [bp+0Ch]
        mov     ah, al
        stosb
        add     di, 13Fh
        stosw
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_0687 ENDP

; --- thunk[31] +06bf ---
_ovr00_dig_status LABEL FAR
_ovr00_fn_06bf PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 689h
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_06bf ENDP

; --- thunk[37] +06d1 ---
_ovr00_dig_play LABEL FAR
_ovr00_fn_06d1 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 68Bh
        lds     si, [bp+6h]
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_06d1 ENDP

; --- thunk[32] +06e6 ---
_ovr00_fn_06e6 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 694h
        lds     si, [bp+6h]
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_06e6 ENDP

; --- thunk[39] +06fb ---
_ovr00_dig_stop LABEL FAR
_ovr00_fn_06fb PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 68Fh
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_06fb ENDP

; --- thunk[36] +070d ---
_ovr00_dig_post_audio LABEL FAR
_ovr00_fn_070d PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    si
        mov     ax, 68Ah
        lds     si, [bp+6h]
        int     66h
        pop     si
        pop     ds
        pop     bp
        retf
_ovr00_fn_070d ENDP

; --- thunk[35] +071e ---
_ovr00_dig_installed LABEL FAR
_ovr00_fn_071e PROC FAR
        push    ds
        push    si
        mov     si, 198h
        xor     ax, ax
        mov     ds, ax
        lds     si, [si]
        or      si, si
        jz      L_075b
        sub     si, 6h
        cmp     word ptr [si], 494Dh
        jnz     L_0748
        cmp     word ptr [si+2h], 4944h
        jnz     L_0748
        mov     ax, 701h
        int     66h
        or      ax, ax
        jnz     L_0755
        jz      L_075b
L_0748:
        cmp     word ptr [si], 454Bh
        jnz     L_075b
        cmp     word ptr [si+2h], 4E52h
        jnz     L_075b
L_0755:
        mov     ax, 1h
L_0758:
        pop     si
        pop     ds
        retf
L_075b:
        xor     ax, ax
        jmp     short L_0758
_ovr00_fn_071e ENDP

; --- thunk[33] +075f ---
_ovr00_midi_play_seq LABEL FAR
_ovr00_fn_075f PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 702h
        mov     bx, [bp+6h]
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_075f ENDP

; --- thunk[40] +0774 ---
_ovr00_fn_0774 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 703h
        mov     bx, [bp+6h]
        mov     cx, [bp+8h]
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_0774 ENDP

; --- thunk[27] +078c ---
_ovr00_midi_register_xmi LABEL FAR
_ovr00_fn_078c PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 704h
        mov     bx, [bp+6h]
        mov     cx, [bp+8h]
        mov     si, [bp+0Ah]
        mov     di, [bp+0Ch]
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_078c ENDP

; --- thunk[38] +07aa (_ovr00_sound_shutdown) ---
_ovr00_sound_shutdown LABEL FAR
_ovr00_fn_07aa PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 705h
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_07aa ENDP

; --- thunk[29] +07bc ---
_ovr00_midi_status LABEL FAR
_ovr00_fn_07bc PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 70Ch
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_07bc ENDP

; --- thunk[30] +07ce ---
_ovr00_midi_installed LABEL FAR
_ovr00_fn_07ce PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    si
        mov     si, 198h
        xor     ax, ax
        mov     ds, ax
        lds     si, [si]
        or      si, si
        jz      L_07f7
        sub     si, 6h
        cmp     word ptr [si], 494Dh
        jnz     L_07f7
        cmp     word ptr [si+2h], 4944h
        jnz     L_07f7
        mov     ax, 1h
L_07f3:
        pop     si
        pop     ds
        pop     bp
        retf
L_07f7:
        xor     ax, ax
        jmp     short L_07f3
_ovr00_fn_07ce ENDP

; --- thunk[34] +07fb ---
_ovr00_midi_init_drv LABEL FAR
_ovr00_fn_07fb PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     bx, [bp+8h]
        mov     cx, [bp+6h]
        mov     dx, [bp+0Ch]
        mov     si, [bp+0Ah]
        mov     ax, 710h
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_07fb ENDP

; --- thunk[41] +0819 ---
_ovr00_dig_set_pan LABEL FAR
_ovr00_fn_0819 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     dx, [bp+6h]
        mov     ax, 697h
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_0819 ENDP

; --- thunk[28] +082e ---
_ovr00_midi_set_vol LABEL FAR
_ovr00_fn_082e PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        mov     ax, 70Fh
        mov     bx, [bp+6h]
        mov     cx, [bp+8h]
        int     66h
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_082e ENDP

; --- thunk[26] +0846 ---
_ovr00_fill_tri_fast LABEL FAR
_ovr00_fn_0846 PROC FAR
        push    bp
        mov     bp, sp
        sub     sp, 16h
        push    si
        push    di
        push    es
        push    ds
        mov     ax, [bp+14h]
        mov     es, ax
        mov     al, [bp+8h]
        cmp     al, [bp+0Ch]
        jna     L_0872
        mov     bl, [bp+0Ch]
        mov     [bp+0Ch], al
        mov     [bp+8h], bl
        mov     ax, [bp+6h]
        mov     bx, [bp+0Ah]
        mov     [bp+6h], bx
        mov     [bp+0Ah], ax
L_0872:
        mov     al, [bp+8h]
        cmp     al, [bp+10h]
        jna     L_088f
        mov     bl, [bp+10h]
        mov     [bp+10h], al
        mov     [bp+8h], bl
        mov     ax, [bp+6h]
        mov     bx, [bp+0Eh]
        mov     [bp+6h], bx
        mov     [bp+0Eh], ax
L_088f:
        mov     al, [bp+0Ch]
        cmp     al, [bp+10h]
        jna     L_08ac
        mov     bl, [bp+10h]
        mov     [bp+10h], al
        mov     [bp+0Ch], bl
        mov     ax, [bp+0Ah]
        mov     bx, [bp+0Eh]
        mov     [bp+0Ah], bx
        mov     [bp+0Eh], ax
L_08ac:
        mov     ax, [bp+0Eh]
        sub     ax, [bp+6h]
        cwd
        shl     dx, 1
        inc     dx
        mov     [bp-12h], dx
        xor     ch, ch
        mov     cl, [bp+10h]
        sub     cl, [bp+8h]
        mov     [bp-14h], cl
        mov     [bp-0Ch], cl
        jnz     L_08cf
        xor     ax, ax
        xor     dx, dx
        jmp     short L_08d8
L_08cf:
        cwd
        idiv    cx
        or      dx, dx
        jns     L_08d8
        neg     dx
L_08d8:
        mov     [bp-10h], dl
        add     ax, 140h
        mov     [bp-0Eh], ax
        shr     byte ptr [bp-0Ch], 1
        mov     ax, [bp+0Ah]
        sub     ax, [bp+6h]
        cwd
        shl     dx, 1
        inc     dx
        mov     [bp-8h], dx
        xor     ch, ch
        mov     cl, [bp+0Ch]
        sub     cl, [bp+8h]
        mov     [bp-2h], cl
        mov     [bp-0Ah], cl
        jnz     L_0907
        xor     ax, ax
        xor     dx, dx
        jmp     short L_0910
L_0907:
        cwd
        idiv    cx
        or      dx, dx
        jns     L_0910
        neg     dx
L_0910:
        mov     [bp-6h], dl
        add     ax, 140h
        mov     [bp-4h], ax
        shr     byte ptr [bp-2h], 1
        mov     si, [bp+6h]
        mov     ah, [bp+8h]
        xor     al, al
        add     si, ax
        shr     ax, 1
        shr     ax, 1
        add     si, ax
        mov     di, si
        or      cl, cl
        jz      L_0935
        call    near ptr L_098a
L_0935:
        mov     ax, [bp+0Eh]
        sub     ax, [bp+0Ah]
        cwd
        shl     dx, 1
        inc     dx
        mov     [bp-8h], dx
        xor     ch, ch
        mov     cl, [bp+10h]
        sub     cl, [bp+0Ch]
        mov     [bp-0Ah], cl
        mov     [bp-2h], cl
        jnz     L_0958
        xor     ax, ax
        xor     dx, dx
        jmp     short L_0961
L_0958:
        cwd
        idiv    cx
        or      dx, dx
        jns     L_0961
        neg     dx
L_0961:
        mov     [bp-6h], dl
        add     ax, 140h
        mov     [bp-4h], ax
        shr     byte ptr [bp-2h], 1
        mov     si, [bp+0Ah]
        mov     ah, [bp+0Ch]
        xor     al, al
        add     si, ax
        shr     ax, 1
        shr     ax, 1
        add     si, ax
        inc     cl
        call    near ptr L_098a
        pop     ds
        pop     es
        pop     di
        pop     si
        mov     sp, bp
        pop     bp
        retf
L_098a:
        mov     bl, [bp-6h]
        mov     bh, [bp-10h]
        mov     dl, [bp-2h]
        mov     dh, [bp-0Ch]
        mov     al, [bp+12h]
L_0999:
        push    cx
        cld
        push    di
        mov     cx, di
        sub     cx, si
        jns     L_09a5
        neg     cx
        std
L_09a5:
        inc     cx
        mov     di, si
        rep     stosb
        pop     di
        add     si, [bp-4h]
        sub     dl, bl
        jnc     L_09b8
        add     si, [bp-8h]
        add     dl, [bp-0Ah]
L_09b8:
        add     di, [bp-0Eh]
        sub     dh, bh
        jnc     L_09c5
        add     di, [bp-12h]
        add     dh, [bp-14h]
L_09c5:
        pop     cx
        loop    L_0999
        cld
        retn
_ovr00_fn_0846 ENDP

; --- thunk[25] +09c9 ---
_ovr00_hline_clip LABEL FAR
_ovr00_fn_09c9 PROC FAR
        push    bp
        mov     bp, sp
        push    di
        push    es
        push    ds
        mov     di, [bp+6h]
        mov     cx, [bp+8h]
        cmp     di, cx
        jng     L_09db
        xchg    cx, di
L_09db:
        lds     bx, [bp+0Eh]
        cmp     di, [bx]
        jnl     L_09e4
        mov     di, [bx]
L_09e4:
        cmp     cx, [bx+4h]
        jng     L_09ec
        mov     cx, [bx+4h]
L_09ec:
        sub     cx, di
        jl      L_0a13
        mov     dh, [bp+0Ah]
        cmp     dh, [bx+2h]
        jc      L_0a13
        cmp     dh, [bx+6h]
        ja      L_0a13
        inc     cx
        xor     dl, dl
        add     di, dx
        shr     dx, 1
        shr     dx, 1
        add     di, dx
        mov     dx, [bx+8h]
        mov     es, dx
        mov     al, [bp+0Ch]
        cld
        rep     stosb
L_0a13:
        pop     ds
        pop     es
        pop     di
        pop     bp
        retf
_ovr00_fn_09c9 ENDP

; --- thunk[24] +0a18 (_ovr00_detect_windows) ---
_ovr00_detect_windows LABEL FAR
_ovr00_detect_cpu_speed LABEL FAR
_ovr00_fn_0a18 PROC FAR
        push    bp
        mov     bp, sp
        mov     ax, 1600h
        int     2Fh
        xor     ah, ah
        pop     bp
        retf
_ovr00_fn_0a18 ENDP

; --- thunk[22] +0a24 ---
_ovr00_fn_0a24 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    di
        les     di, [bp+6h]
        add     di, [bp+0Ah]
        add     di, [bp+0Ah]
        mov     ax, [bp+0Ch]
        mov     bx, 128h
        mul     bx
        add     di, ax
        mov     cx, [bp+10h]
        sub     cx, [bp+0Ch]
        inc     cx
        mov     dx, [bp+0Eh]
        sub     dx, [bp+0Ah]
        inc     dx
        mov     si, di
        mov     ax, [bp+12h]
L_0a4f:
        push    cx
        mov     cx, dx
L_0a52:
        or      es:[di], ax
        add     di, 2h
        loop    L_0a52
        pop     cx
        add     si, 128h
        mov     di, si
        loop    L_0a4f
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_0a24 ENDP

; --- thunk[23] +0a67 ---
_ovr00_fn_0a67 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    di
        push    si
        les     di, [bp+6h]
        add     di, [bp+0Ah]
        add     di, [bp+0Ah]
        mov     ax, [bp+0Ch]
        mov     bx, 128h
        mul     bx
        add     di, ax
        mov     cx, [bp+10h]
        sub     cx, [bp+0Ch]
        inc     cx
        mov     dx, [bp+0Eh]
        sub     dx, [bp+0Ah]
        inc     dx
        mov     si, di
        mov     ax, [bp+12h]
L_0a93:
        push    cx
        mov     cx, dx
L_0a96:
        and     es:[di], ax
        add     di, 2h
        loop    L_0a96
        pop     cx
        add     si, 128h
        mov     di, si
        loop    L_0a93
        pop     si
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_0a67 ENDP

; --- thunk[20] +0aac ---
_ovr00_fn_0aac PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        push    bx
        push    cx
        cld
        lds     si, [bp+6h]
        les     di, [bp+0Ah]
        mov     dx, di
        xor     ah, ah
        mov     bp, 0C8h
L_0ac3:
        mov     di, dx
        lodsb
        mov     bl, al
        test    bl, bl
        jmp     short L_0ae6
        nop
L_0acd:
        lodsb
        test    al, al
        js      L_0ade
        mov     cx, ax
        lodsb
        rep     stosb
        dec     bl
        jnz     L_0acd
        jmp     short L_0ae8
        nop
L_0ade:
        neg     al
        mov     cx, ax
        rep     movsb
        dec     bl
L_0ae6:
        jnz     L_0acd
L_0ae8:
        add     dx, 140h
        dec     bp
        jnz     L_0ac3
        pop     cx
        pop     bx
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_0aac ENDP

; --- thunk[19] +0af7 ---
_ovr00_fn_0af7 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    ds
        push    si
        push    di
        push    bx
        push    cx
        cld
        lds     si, [bp+6h]
        les     di, [bp+0Ah]
        lodsw
        mov     dx, 140h
        mul     dx
        add     di, ax
        lodsw
        mov     bp, ax
        mov     dx, di
        xor     ah, ah
L_0b16:
        mov     di, dx
        lodsb
        mov     bl, al
        test    bl, bl
        jmp     short L_0b3c
        nop
L_0b20:
        lodsb
        add     di, ax
        lodsb
        test    al, al
        js      L_0b33
        mov     cx, ax
        rep     movsb
        dec     bl
        jnz     L_0b20
        jmp     short L_0b3e
        nop
L_0b33:
        neg     al
        mov     cx, ax
        lodsb
        rep     stosb
        dec     bl
L_0b3c:
        jnz     L_0b20
L_0b3e:
        add     dx, 140h
        dec     bp
        jnz     L_0b16
        pop     cx
        pop     bx
        pop     di
        pop     si
        pop     ds
        pop     es
        pop     bp
        retf
_ovr00_fn_0af7 ENDP

; --- thunk[14] +0b4d ---
_ovr00_fn_0b4d PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    si
        push    di
        push    cx
        push    bx
        cld
        lds     si, [bp+6h]
        mov     di, 0h
        lodsw
        mov     bx, ax
        test    bx, bx
        jmp     short L_0b82
        nop
L_0b64:
        lodsb
        add     di, ax
        lodsb
        mov     cx, ax
        or      cx, cx
        jnz     L_0b71
        mov     cx, 100h
L_0b71:
        mov     dx, 3C8h
        mov     ax, di
        out     dx, al
        inc     di
        inc     dx
        lodsb
        out     dx, al
        lodsb
        out     dx, al
        lodsb
        out     dx, al
        loop    L_0b71
        dec     bx
L_0b82:
        jnz     L_0b64
        pop     bx
        pop     cx
        pop     di
        pop     si
        pop     ds
        pop     bp
        retf
_ovr00_fn_0b4d ENDP

; --- thunk[18] +0b8b (_ovr00_vga_wait_vsync) ---
_ovr00_vga_wait_vsync LABEL FAR
_ovr00_fn_0b8b PROC FAR
        mov     dx, 3DAh
L_0b8e:
        in      al, dx
        test    al, 8h
        jz      L_0b8e
        retf
_ovr00_fn_0b8b ENDP

; --- thunk[15] +0b94 ---
_ovr00_fn_0b94 PROC FAR
        push    bp
        mov     bp, sp
        push    cx
        mov     ax, [bp+6h]
        mov     dx, [bp+8h]
        mov     cl, 4h
        shr     ax, cl
        add     dx, ax
        mov     ax, [bp+6h]
        and     ax, 0Fh
        pop     cx
        pop     bp
        retf
_ovr00_fn_0b94 ENDP

; --- thunk[17] +0bad ---
_ovr00_fn_0bad PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    di
        push    ds
        push    si
        push    cx
        lds     si, [bp+6h]
        les     di, [bp+0Ah]
        mov     cx, [bp+0Eh]
        cld
        rep     movsw
        pop     cx
        pop     si
        pop     ds
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_0bad ENDP

; --- thunk[21] +0bc8 ---
_ovr00_fn_0bc8 PROC FAR
        push    bp
        mov     bp, sp
        push    es
        push    di
        push    cx
        les     di, [bp+6h]
        mov     cx, [bp+0Ah]
        xor     ax, ax
        cld
        rep     stosw
        pop     cx
        pop     di
        pop     es
        pop     bp
        retf
_ovr00_fn_0bc8 ENDP

; --- thunk[16] +0bde ---
_ovr00_fn_0bde PROC FAR
        push    bp
        mov     bp, sp
        push    ds
        push    si
        push    di
        push    cx
        push    bx
        cld
        lds     si, [bp+6h]
        les     di, [bp+0Ah]
        lodsw
        mov     bx, ax
        test    bx, bx
        jmp     short L_0c0d
        nop
L_0bf5:
        lodsb
        add     di, ax
        add     di, ax
        add     di, ax
        lodsb
        or      al, al
        jnz     L_0c04
        mov     ax, 100h
L_0c04:
        mov     cx, ax
        add     cx, ax
        add     cx, ax
        rep     movsb
        dec     bx
L_0c0d:
        jnz     L_0bf5
        pop     bx
        pop     cx
        pop     di
        pop     si
        pop     ds
        pop     bp
        retf
_ovr00_fn_0bde ENDP

        END
