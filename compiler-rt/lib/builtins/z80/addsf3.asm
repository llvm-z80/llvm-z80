; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___subsf3
    .globl  ___addsf3
;===------------------------------------------------------------------------===;
;@ float __subsf3(float a, float b)
;@     ensures
;@         same(result, a - b);
;@         !__builtin_issignaling(result);
;@     tests
;@         samples 100000000;
;===------------------------------------------------------------------------===;
___subsf3:
    push    hl
    ld      hl, #7
    add     hl, sp
    ld      a, (hl)
    xor     #0x80
    ld      (hl), a         ; b = -b
    pop     hl
;===------------------------------------------------------------------------===;
;@ float __addsf3(float a, float b)
;@     ensures
;@         same(result, a + b);
;@         !__builtin_issignaling(result);
;@     tests
;@         samples 100000000;
;===------------------------------------------------------------------------===;
___addsf3:
    pop     iy              ; return address
    pop     bc
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a            ; exponent of a, carry = its sign
    ex      (sp), hl
    push    de              ; the stack = a, HL:BC = b
    ld      d, a
    ld      a, #0
    rra
    xor     h
    ld      e, a            ; b with "signs differ" as its sign
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a            ; exponent of b
    ; Let x be the operand with the larger exponent and y the other one.
    ; Keep x on the stack and y in HL:DE, with "signs differ" as its sign.
    sub     d
    jr      z, ___addsf3_b_smaller
    jr      nc, ___addsf3_a_smaller
    neg
___addsf3_b_smaller:
    ld      h, e
    ld      d, b
    ld      e, c
    jr      ___addsf3_ordered
___addsf3_a_smaller:
    rl      e
    pop     de
    ex      (sp), hl
    push    bc
    rl      h
    rrc     h
___addsf3_ordered:
    ld      b, a                        ; exponent difference
    ld      c, l
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a                        ; exponent of y
    jp      z, ___addsf3_y_subnormal
    set     7, c                        ; implicit bit
    add     a, b
    inc     a
    jp      z, ___addsf3_special
    ld      a, b
___addsf3_align:
    cp      #26
    jr      nc, ___addsf3_return_x      ; y is below half an ulp of x
    ; Shift C:D:E right by A bits into the guard byte B.
    ld      l, a
    and     #7
    ld      b, a
    jr      z, ___addsf3_bits_done
    xor     a
___addsf3_bit:
    srl     c
    rr      d
    rr      e
    rra
    djnz    ___addsf3_bit
    ld      b, a
___addsf3_bits_done:
    ld      a, l
    and     #0x18
    jr      z, ___addsf3_aligned
___addsf3_byte:
    inc     b
    dec     b
    jr      z, ___addsf3_exact
    set     0, e            ; keep lost bits in bit 0
___addsf3_exact:
    ld      b, e
    ld      e, d
    ld      d, c
    ld      c, #0
    sub     #8
    jr      nz, ___addsf3_byte
___addsf3_aligned:
    rl      h
    pop     hl
    jp      c, ___addsf3_subtract
    add     hl, de
    ex      de, hl
    pop     hl
    ld      a, l
    set     7, a            ; implicit bit
    adc     a, c
    jr      nc, ___addsf3_same_exponent
    rra
    rr      d
    rr      e
    rr      b
    jr      nc, ___addsf3_carry_exact
    set     0, b
___addsf3_carry_exact:
    ; Add 1 to the exponent. The implicit bit of A carries into it.
    ld      c, a
    ld      a, l
    and     #0x80
    add     a, c
    ld      l, a
    jr      c, ___addsf3_next_h
    ld      a, h
    or      #0x80
    inc     a
    jr      nz, ___addsf3_round
    ld      l, #0x80        ; infinity
    ld      d, a
    ld      e, a
    jp      (iy)
___addsf3_next_h:
    inc     h
    jr      ___addsf3_round
___addsf3_return_x:
    pop     de
    pop     hl
    jp      (iy)
___addsf3_same_exponent:
    add     a, a
    rl      l
    rra
    ld      l, a
___addsf3_round:
    ; Round up if the guard byte is above 0x80, or is 0x80 and E is odd.
    ld      a, e
    rra
    ld      a, b
    adc     a, #0x7F
    jr      nc, ___addsf3_done
    inc     e
    jr      nz, ___addsf3_done
    inc     d
    jr      nz, ___addsf3_done
    inc     hl
___addsf3_done:
    jp      (iy)
___addsf3_y_subnormal:
    ; The exponent of a subnormal counts as 1.
    or      b
    jr      z, ___addsf3_both_subnormal
    dec     a
    cp      #254
    jp      nz, ___addsf3_align
___addsf3_special:
    ; x is infinite or NaN, and so is y if B = 0.
    inc     b
    dec     b
    jr      nz, ___addsf3_x_special
    ld      a, l
    add     a, a
    or      d
    or      e
    jr      nz, ___addsf3_nan
    bit     7, h
    jr      z, ___addsf3_x_special
___addsf3_nan:
    pop     de
    pop     hl
___addsf3_x_nan:
    ld      hl, #0x7FC0
    ld      de, #0
    jp      (iy)
___addsf3_x_special:
    pop     de
    pop     hl
    ld      a, l
    add     a, a
    or      d
    or      e
    jr      nz, ___addsf3_x_nan
    jp      (iy)
___addsf3_both_subnormal:
    rl      h
    pop     hl
    jr      c, ___addsf3_both_implicit
    add     hl, de
    ex      de, hl
    pop     hl
    ld      a, l
    adc     a, c
    ld      l, a
    jp      (iy)
___addsf3_both_implicit:
    set     7, c            ; as x gets one too
___addsf3_subtract:
    xor     a
    sub     b
    ld      b, a
    sbc     hl, de
    ex      de, hl
    pop     hl
    ld      a, l
    set     7, a            ; implicit bit
    sbc     a, c
    jr      c, ___addsf3_negative
    jp      m, ___addsf3_same_exponent
___addsf3_cancelled:
    ld      c, a
    or      d
    or      e
    or      b
    jr      z, ___addsf3_zero
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    jr      nz, ___addsf3_x_normal
    inc     a
___addsf3_x_normal:
    ld      l, c
    ld      c, a            ; exponent
    ld      a, l
    ex      de, hl
___addsf3_normalize:
    ; Shift A:H:L:B left up to the implicit bit, or until the exponent is 1.
    dec     c
    jr      z, ___addsf3_pack
    sla     b
    adc     hl, hl
    adc     a, a
    jp      p, ___addsf3_normalize
    dec     c
___addsf3_pack:
    ; Add A:H:L to C << 23, so that the implicit bit adds the missing 1.
    ex      de, hl
    srl     c
    jr      nc, ___addsf3_even_exponent
    add     a, #0x80
    jr      nc, ___addsf3_even_exponent
    inc     c
___addsf3_even_exponent:
    ld      l, a
    ld      a, h
    and     #0x80
    or      c
    ld      h, a
    jp      ___addsf3_round
___addsf3_zero:
    ld      h, a
    ld      l, a
    jp      (iy)
___addsf3_negative:
    ; Only equal exponents get here, so the guard byte is zero.
    ld      c, a
    ld      a, h
    xor     #0x80
    ld      h, a
    xor     a
    sub     e
    ld      e, a
    ld      a, b
    sbc     a, d
    ld      d, a
    ld      a, b
    sbc     a, c
    jr      ___addsf3_cancelled
