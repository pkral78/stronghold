; Resident seg[2] (038e:0002..01ca, 457 bytes)
; Mouse interrupt callback trampoline, INT 33h initializer, and transparent row blitter.

        .286
        .MODEL LARGE

        EXTRN   _mouse_isr_update:FAR

        PUBLIC  _mouse_init
        PUBLIC  _blit_transparent_row

        .CODE

isr_stack   db  256 dup (0)
saved_ds    dw  0
saved_ss    dw  0
saved_sp    dw  0

mouse_isr_cb PROC FAR
        cli
        push    ax
        push    bx
        push    cx
        push    dx
        push    di
        push    si
        push    ds
        push    es
        test    al, 3
        jz      @@done
        mov     cs:saved_ss, ss
        mov     cs:saved_sp, sp
        mov     bx, offset isr_stack
        add     bx, 0FEh
        push    cs
        pop     ss
        mov     sp, bx
        mov     ds, cs:saved_ds
        push    ax
        push    dx
        push    cx
        call    far ptr _mouse_isr_update
        mov     ss, cs:saved_ss
        mov     sp, cs:saved_sp
@@done:
        pop     es
        pop     ds
        pop     si
        pop     di
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        sti
        retf
mouse_isr_cb ENDP

_mouse_init PROC FAR
        push    bp
        mov     bp, sp
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    es
        push    ds
        mov     cs:saved_ds, ds
        xor     ax, ax
        int     33h
        cmp     ax, 0FFFFh
        jne     @@no_mouse
        mov     ax, 7
        xor     cx, cx
        mov     dx, 27Fh
        int     33h
        mov     ax, 8
        xor     cx, cx
        mov     dx, 0C7h
        int     33h
        mov     ax, 0Fh
        mov     cx, 0Ch
        mov     dx, 16h
        int     33h
        push    cs
        pop     es
        mov     dx, offset mouse_isr_cb
        mov     ax, 0Ch
        mov     cx, 3
        int     33h
        pop     ds
        pop     es
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        xor     ax, ax
        pop     bp
        retf
@@no_mouse:
        pop     ds
        pop     es
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        mov     ax, 1
        pop     bp
        retf
_mouse_init ENDP

_blit_transparent_row PROC FAR
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        push    es
        cld
        lds     si, [bp+0Ah]
        les     di, [bp+6]
        mov     cx, [bp+0Eh]
@@loop:
        lodsb
        or      al, al
        jz      @@skip
        stosb
        loop    @@loop
        jmp     short @@exit
        nop
@@skip:
        inc     di
        loop    @@loop
@@exit:
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        retf
_blit_transparent_row ENDP

        END
