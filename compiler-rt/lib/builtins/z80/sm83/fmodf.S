; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _fmodf
;===------------------------------------------------------------------------===;
;@ float fmodf(float a, float b)
;@     ensures
;@         same(result, fmodf(a, b));
;@     tests
;@         example a = 0x1.fffffep127f, b = 0x1p-149f;
;@         example a = 0x1.fffffep127f, b = 0x1.fffffep-127f;
;@         example a = 0x1.8p-140f, b = 0x1p-148f;
;@         example a = -5.5f, b = 2.0f;
;@         example a = 6.0f, b = -3.0f;
;===------------------------------------------------------------------------===;
_fmodf:
    ld      a, e
    rlca
    ld      a, d
    rla                         ; A = exponent of a
    inc     a
    jp      z, __fmodf_nan      ; a is infinite or NaN
    set     7, e                ; the hidden bit
    dec     a
    jr      nz, __fmodf_a_done
    res     7, e                ; a subnormal takes exponent 1
    inc     a
__fmodf_a_done:
    push    de
    push    bc
    ld      d, a                ; D = exponent of a
    ldhl    sp, #6
    ld      a, (hl+)
    ld      c, a
    ld      a, (hl+)
    ld      b, a
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, a                ; HL:BC = b
    ld      e, #0
    ld      a, l
    rlca
    ld      a, h
    rla
    ld      h, a                ; H = exponent of b
    set     7, l                ; the hidden bit
    or      a
    jr      z, __fmodf_b_small
    inc     a
    jr      nz, __fmodf_b_done
    ld      a, l
    add     a, a
    or      b
    or      c
    jr      nz, __fmodf_nan_pop ; b is NaN
    jr      __fmodf_b_done
__fmodf_b_small:
    ; A subnormal b takes exponent 1 and is shifted up by E places.
    res     7, l
    inc     h
    ld      a, l
    or      b
    or      c
    jr      z, __fmodf_nan_pop  ; b = 0
__fmodf_b_shift:
    sla     c
    rl      b
    rl      l
    inc     e
    bit     7, l
    jr      z, __fmodf_b_shift
__fmodf_b_done:
    ld      a, d
    sub     h                   ; A = exponent of a - exponent of b
    jr      c, __fmodf_a        ; |a| < |b|
    ld      d, l
    ld      l, e
    push    hl                  ; the exponent of b and the shift
    ld      h, b
    ld      l, c                ; D:HL = mantissa of b
    push    hl
    ldhl    sp, #4
    ld      c, (hl)
    inc     hl
    ld      b, (hl)
    inc     hl
    ld      e, (hl)
    pop     hl                  ; E:BC = mantissa of a
    call    __fmodf_divide
    push    hl
    ldhl    sp, #2
    ld      a, (hl)             ; A = the shift
    pop     hl
    or      a
    call    nz, __fmodf_divide
    pop     hl                  ; H = exponent, L = the shift
    pop     af
    ld      a, e
    or      b
    or      c
    jr      nz, __fmodf_down_start
    ld      h, a                ; the remainder is 0
    jr      __fmodf_pack
__fmodf_down:
    ; Undo the shift of a subnormal b.
    srl     e
    rr      b
    rr      c
    dec     l
__fmodf_down_start:
    inc     l
    dec     l
    jr      nz, __fmodf_down
__fmodf_up:
    ; Shift up to the hidden bit while the exponent stays above 1.
    bit     7, e
    jr      nz, __fmodf_pack
    dec     h
    jr      z, __fmodf_pack     ; subnormal
    sla     c
    rl      b
    rl      e
    jr      __fmodf_up
__fmodf_pack:
    sla     e                   ; drop the hidden bit
    srl     h
    rr      e
    pop     af                  ; A = sign of a
    and     #0x80
    or      h
    ld      d, a
    jr      __fmodf_ret
__fmodf_a:
    ; Bit 7 of E is the low bit of the exponent again.
    add     a, h
    rra
    pop     bc
    pop     de
    jr      c, __fmodf_ret
    res     7, e
    jr      __fmodf_ret
__fmodf_nan_pop:
    add     sp, #4
__fmodf_nan:
    ld      de, #0x7FC0
    ld      bc, #0
__fmodf_ret:
    pop     hl              ; HL = return address
    add     sp, #4
    jp      (hl)
    ; Reduce E:BC modulo D:HL, then A times more after a shift up.
__fmodf_divide:
    inc     a
__fmodf_loop:
    push    af
    ld      a, c
    sub     l
    ld      a, b
    sbc     a, h
    ld      a, e
    sbc     a, d
    jr      c, __fmodf_next
__fmodf_subtract:
    ld      a, c
    sub     l
    ld      c, a
    ld      a, b
    sbc     a, h
    ld      b, a
    ld      a, e
    sbc     a, d
    ld      e, a
__fmodf_next:
    pop     af
    dec     a
    ret     z
    sla     c
    rl      b
    rl      e
    jr      nc, __fmodf_loop
    push    af
    jr      __fmodf_subtract
