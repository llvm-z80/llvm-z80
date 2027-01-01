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
    pop     iy                  ; IY = return address
    pop     bc                  ; BC = low half of b
    ld      a, l
    rlca
    ld      a, h
    rla                         ; A = exponent of a
    inc     a
    jp      z, __fmodf_nan      ; a is infinite or NaN
    set     7, l                ; the hidden bit
    dec     a
    jr      nz, __fmodf_a_done
    res     7, l                ; a subnormal takes exponent 1
    inc     a
__fmodf_a_done:
    ex      (sp), hl            ; HL = high half of b
    push    de
    ld      d, a                ; D = exponent of a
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
    ld      d, a
    ld      a, l
    ld      l, e
    ex      (sp), hl            ; push the exponent of b and the shift
    ld      e, c
    ld      c, a
    ld      a, b
    ld      b, d
    ld      d, a                ; C:DE = mantissa of b
    push    hl
    ld      hl, #4
    add     hl, sp
    ld      a, (hl)
    pop     hl                  ; A:HL = mantissa of a
    call    __fmodf_divide
    ex      (sp), hl
    ld      b, l
    ex      (sp), hl            ; B = the shift
    inc     b
    dec     b
    call    nz, __fmodf_divide
    pop     bc                  ; B = exponent, C = the shift
    ld      d, a
    or      h
    or      l
    ld      a, d
    jr      nz, __fmodf_down_start
    ld      b, a                ; the remainder is 0
    jr      __fmodf_pack
__fmodf_down:
    ; Undo the shift of a subnormal b.
    srl     a
    rr      h
    rr      l
    dec     c
__fmodf_down_start:
    inc     c
    dec     c
    jr      nz, __fmodf_down
__fmodf_up:
    ; Shift up to the hidden bit while the exponent stays above 1.
    or      a
    jp      m, __fmodf_pack
    dec     b
    jr      z, __fmodf_pack     ; subnormal
    add     hl, hl
    adc     a, a
    jr      __fmodf_up
__fmodf_pack:
    add     a, a                ; drop the hidden bit
    srl     b
    rra
    ex      de, hl
    pop     hl                  ; H = sign of a
    ld      l, a
    ld      a, h
    and     #0x80
    or      b
    ld      h, a
    jp      (iy)
__fmodf_a:
    ; Bit 7 of L is the low bit of the exponent again.
    add     a, h
    rra
    pop     de
    pop     hl
    jr      c, __fmodf_ret
    res     7, l
__fmodf_ret:
    jp      (iy)
__fmodf_nan_pop:
    pop     hl
__fmodf_nan:
    pop     hl
    ld      hl, #0x7FC0
    ld      de, #0
    jp      (iy)
    ; Reduce A:HL modulo C:DE, then B times more after a shift up.
__fmodf_divide:
    inc     b
    or      a
    jr      __fmodf_subtract
__fmodf_loop:
    add     hl, hl
    adc     a, a
    jr      c, __fmodf_over
__fmodf_subtract:
    sbc     hl, de
    sbc     a, c
    jr      nc, __fmodf_next
    add     hl, de
    adc     a, c
__fmodf_next:
    djnz    __fmodf_loop
    ret
__fmodf_over:
    or      a
    sbc     hl, de
    sbc     a, c
    djnz    __fmodf_loop
    ret
