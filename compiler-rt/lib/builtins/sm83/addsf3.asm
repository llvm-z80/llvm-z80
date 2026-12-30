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
    ldhl    sp, #5
    ld      a, (hl)
    xor     #0x80
    ld      (hl), a         ; b = -b
;===------------------------------------------------------------------------===;
;@ float __addsf3(float a, float b)
;@     ensures
;@         same(result, a + b);
;@         !__builtin_issignaling(result);
;@     tests
;@         samples 100000000;
;===------------------------------------------------------------------------===;
___addsf3:
    ldhl    sp, #4
    ld      a, (hl+)
    add     a, a
    ld      a, (hl)
    adc     a, a
    ld      l, a            ; L = exponent of b
    ld      a, e
    add     a, a
    ld      a, d
    adc     a, a
    ld      h, a            ; H = exponent of a
    ; Let x be the operand with the larger exponent and y the other one.
    ; Keep x on the stack and y in DEBC.
    ld      a, l
    sub     h
    jr      nc, ___addsf3_ordered
    push    hl
    ldhl    sp, #4
    ld      a, c
    ld      c, (hl)
    ld      (hl+), a
    ld      a, b
    ld      b, (hl)
    ld      (hl+), a
    ld      a, e
    ld      e, (hl)
    ld      (hl+), a
    ld      a, d
    ld      d, (hl)
    ld      (hl), a
    pop     hl
    ld      a, h
    ld      h, l
    ld      l, a
    sub     h
___addsf3_ordered:
    ; A = exponent difference, L = exponent of x, H = exponent of y
    inc     l
    jp      z, ___addsf3_special
    dec     l
    cp      #26
    jp      nc, ___addsf3_load_x        ; y is below half an ulp of x
    inc     h
    dec     h
    jr      z, ___addsf3_y_subnormal
    set     7, e                        ; implicit bit
___addsf3_shift:
    ; Shift E:B:C right by A bits into the guard byte H.
    push    hl              ; exponent of x
    ld      l, a
    and     #7
    ld      h, a
    jr      z, ___addsf3_bits_done
    xor     a
___addsf3_bit:
    srl     e
    rr      b
    rr      c
    rra
    dec     h
    jr      nz, ___addsf3_bit
    ld      h, a
___addsf3_bits_done:
    ld      a, l
    and     #0x18
    jr      z, ___addsf3_aligned
___addsf3_byte:
    inc     h
    dec     h
    jr      z, ___addsf3_exact
    set     0, c            ; keep lost bits in bit 0
___addsf3_exact:
    ld      h, c
    ld      c, b
    ld      b, e
    ld      e, #0
    sub     #8
    jr      nz, ___addsf3_byte
___addsf3_aligned:
    ld      a, d
    ld      d, h            ; D = guard byte
    ldhl    sp, #7
    xor     (hl)            ; bit 7 = signs differ
    dec     hl
    set     7, (hl)         ; implicit bit of x
___addsf3_combine:
    dec     hl
    dec     hl
    add     a, a
    jr      c, ___addsf3_subtract
    ld      a, (hl+)
    add     a, c
    ld      c, a
    ld      a, (hl+)
    adc     a, b
    ld      b, a
    ld      a, (hl)
    adc     a, e
    ld      e, a
    pop     hl
    jr      nc, ___addsf3_round
    rr      e
    rr      b
    rr      c
    rr      d
    jr      nc, ___addsf3_carry_exact
    set     0, d
___addsf3_carry_exact:
    inc     l
    ld      a, l
    inc     a
    jr      nz, ___addsf3_round
    ld      e, #0x80        ; infinity
    ld      b, a
    ld      c, a
    ld      d, a
    jr      ___addsf3_round
___addsf3_y_subnormal:
    ; The exponent of a subnormal counts as 1.
    or      a
    jr      z, ___addsf3_both_subnormal
    dec     a
    jr      ___addsf3_shift
___addsf3_both_subnormal:
    inc     l
    ld      a, d
    ld      d, h
    push    hl
    ldhl    sp, #7
    xor     (hl)
    dec     hl
    jr      ___addsf3_combine
___addsf3_subtract:
    xor     a
    sub     d
    ld      d, a
    ld      a, (hl+)
    sbc     a, c
    ld      c, a
    ld      a, (hl+)
    sbc     a, b
    ld      b, a
    ld      a, (hl)
    sbc     a, e
    ld      e, a
    jr      nc, ___addsf3_positive
    ; Only equal exponents get here, so the guard byte is zero.
    inc     hl
    ld      a, (hl)
    cpl
    ld      (hl), a         ; sign of y
    xor     a
    sub     c
    ld      c, a
    ld      a, d
    sbc     a, b
    ld      b, a
    ld      a, d
    sbc     a, e
    ld      e, a
___addsf3_positive:
    pop     hl
    bit     7, e
    jr      nz, ___addsf3_round
    ld      a, e
    or      b
    or      c
    or      d
    jr      z, ___addsf3_zero
___addsf3_normalize:
    dec     l
    jr      z, ___addsf3_subnormal
    sla     d
    rl      c
    rl      b
    rl      e
    bit     7, e
    jr      z, ___addsf3_normalize
    jr      ___addsf3_round
___addsf3_subnormal:
    inc     l
___addsf3_round:
    ; Pack (L - 1) << 23 plus E:B:C, so that the implicit bit adds the 1.
    dec     l
    xor     a
    srl     l
    rra
    add     a, e
    ld      e, a
    ld      a, l
    adc     a, #0
    ldhl    sp, #5
    xor     (hl)
    and     #0x7F
    xor     (hl)            ; sign of x
    ld      h, d
    ld      d, a
    ; Round up if the guard byte is above 0x80, or is 0x80 and C is odd.
    ld      a, c
    rra
    ld      a, h
    adc     a, #0x7F
    jr      nc, ___addsf3_done
    inc     c
    jr      nz, ___addsf3_done
    inc     b
    jr      nz, ___addsf3_done
    inc     de
___addsf3_done:
    pop     hl
    add     sp, #4
    jp      (hl)
___addsf3_zero:
    ld      d, a
    jr      ___addsf3_done
___addsf3_special:
    ; x is infinite or NaN, and so is y if A = 0.
    or      a
    jr      nz, ___addsf3_x_special
    ld      a, e
    add     a, a
    or      b
    or      c
    jr      nz, ___addsf3_nan
    ldhl    sp, #5
    ld      a, (hl)
    xor     d
    add     a, a
    jr      c, ___addsf3_nan    ; infinity - infinity
___addsf3_x_special:
    ldhl    sp, #2
    ld      a, (hl+)
    or      (hl)
    inc     hl
    ld      b, (hl)
    sla     b
    or      b
    jr      nz, ___addsf3_nan
___addsf3_load_x:
    ldhl    sp, #2
    ld      a, (hl+)
    ld      c, a
    ld      a, (hl+)
    ld      b, a
    ld      a, (hl+)
    ld      e, a
    ld      d, (hl)
    jr      ___addsf3_done
___addsf3_nan:
    ld      de, #0x7FC0
    ld      bc, #0
    jr      ___addsf3_done
