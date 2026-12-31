; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___mulsf3
;===------------------------------------------------------------------------===;
;@ float __mulsf3(float a, float b)
;@     ensures
;@         same(result, a * b);
;@         !__builtin_issignaling(result);
;@     tests
;@         samples 100000000;
;===------------------------------------------------------------------------===;
___mulsf3:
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
    ld      e, a            ; bit 7 = sign of the result
    ld      a, d
    dec     a
    cp      #254
    jp      nc, ___mulsf3_special
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a            ; exponent of b
    dec     a
    cp      #254
    jp      nc, ___mulsf3_special
    inc     a
    add     a, d
    ld      d, a
___mulsf3_multiply:
    ; Sum of the exponents = D, plus 256 if carry is set
    rr      e
    ; Push it and the two upper bytes of a. C:D:E = b, B = low byte of a.
    ld      a, l
    pop     hl
    ex      de, hl
    ex      (sp), hl
    ld      h, d
    set     7, l            ; implicit bit
    push    hl
    ld      h, e
    ld      d, b
    ld      e, c
    ld      c, a
    set     7, c            ; implicit bit
    ld      b, h
    xor     a
    ld      h, a
    ld      l, a
    call    ___mulsf3_byte
    ; Swap the low product byte for the next byte of a.
    ex      (sp), hl
    push    af
    ld      a, b
    ld      b, h
    ld      h, a
    pop     af
    ex      (sp), hl
    call    ___mulsf3_byte
    ex      (sp), hl
    push    af
    ld      a, b
    ld      b, l
    ld      l, a
    pop     af
    ex      (sp), hl
    call    ___mulsf3_byte
    ; Shift the product A:H:L:B left until its leading 1 falls out.
    ld      c, #131
___mulsf3_normalize:
    dec     c
    sla     b
    adc     hl, hl
    rla
    jr      nc, ___mulsf3_normalize
    ; Product = 1.LDE, with the round bit in bit 0 of E and sticky bits in H
    ex      de, hl
    ld      l, a
    ld      a, b
    ld      h, c
    pop     bc
    or      b
    or      c
    ld      b, a
    ld      a, h
    ld      h, b
    pop     bc
    add     a, b
    ld      b, a            ; exponent of the result, if in range
    sbc     a, a
    xor     c
    jp      p, ___mulsf3_range
    ld      a, b
    dec     a
    cp      #254
    jr      nc, ___mulsf3_edge
___mulsf3_round:
    ; On a tie, clear the round bit if the bit above it is even.
    ld      a, h
    or      a
    jr      nz, ___mulsf3_pack
    bit     1, e
    jr      nz, ___mulsf3_pack
    res     0, e
___mulsf3_pack:
    ; B = exponent, bit 6 of C = sign.
    ld      a, c
    add     a, a
    add     a, a
    ld      a, b
    rra
    ld      h, a
    rr      l
    rr      d
    rr      e
    jr      nc, ___mulsf3_done
    inc     e
    jr      nz, ___mulsf3_done
    inc     d
    jr      nz, ___mulsf3_done
    inc     hl
___mulsf3_done:
    jp      (iy)
___mulsf3_edge:
    inc     a
    jr      z, ___mulsf3_subnormal
    jr      ___mulsf3_overflow
___mulsf3_range:
    bit     7, c
    jr      z, ___mulsf3_subnormal
___mulsf3_overflow:
    ld      a, c
    add     a, a
    jr      ___mulsf3_infinity_sign
___mulsf3_subnormal:
    ; Shift right by 1 - B bits and collect the lost bits in H.
    ld      a, #1
    sub     b
    cp      #25
    jr      nc, ___mulsf3_underflow
    ld      b, a
    scf
___mulsf3_down:
    rr      l
    rr      d
    rr      e
    jr      nc, ___mulsf3_down_exact
    set     0, h
___mulsf3_down_exact:
    or      a
    djnz    ___mulsf3_down
    jr      ___mulsf3_round
___mulsf3_underflow:
    ld      a, c
    add     a, a
    jp      ___mulsf3_zero_sign
___mulsf3_special:
    pop     de
    ; HL:BC = b and (SP):DE = a
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    inc     a
    jr      nz, ___mulsf3_b_finite
    ld      a, l
    add     a, a
    or      b
    or      c
    jr      nz, ___mulsf3_nan
    ex      (sp), hl
    ld      a, h
    add     a, a
    or      l
    or      d
    or      e
    jr      z, ___mulsf3_nan    ; 0 * infinity
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    inc     a
    jr      nz, ___mulsf3_infinity
    jr      ___mulsf3_a_special
___mulsf3_nan:
    pop     bc
    ld      hl, #0x7FC0
    jr      ___mulsf3_low_zero
___mulsf3_b_finite:
    ex      (sp), hl
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    inc     a
    jr      nz, ___mulsf3_a_finite
    ex      (sp), hl
    ld      a, h
    add     a, a
    or      l
    or      b
    or      c
    ex      (sp), hl
    jr      z, ___mulsf3_nan    ; infinity * 0
___mulsf3_a_special:
    ld      a, l
    add     a, a
    or      d
    or      e
    jr      nz, ___mulsf3_nan
___mulsf3_infinity:
    pop     bc
    ld      a, h
    xor     b
___mulsf3_infinity_sign:
    or      #0x7F
    ld      h, a
    ld      l, #0x80
    jr      ___mulsf3_low_zero
___mulsf3_a_finite:
    dec     a
    jr      z, ___mulsf3_a_subnormal
    set     7, l
    dec     a
___mulsf3_a_subnormal:
    inc     a                   ; the exponent of a subnormal counts as 1
    ex      (sp), hl
    push    de
    ld      e, a
    ld      d, #0
    ; HL:BC = b and the stack = a, with its implicit bit
    ld      a, h
    add     a, a
    or      l
    or      b
    or      c
    jr      z, ___mulsf3_b_zero
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    jr      z, ___mulsf3_b_subnormal
    add     a, e
    ld      e, a
    ld      a, d
    adc     a, a
    ld      d, a
    jr      ___mulsf3_b_ready
___mulsf3_b_subnormal:
    inc     de
___mulsf3_b_up:
    dec     de
    sla     c
    rl      b
    rl      l
    bit     7, l
    jr      z, ___mulsf3_b_up
___mulsf3_b_ready:
    push    hl
    ld      hl, #2
    add     hl, sp
    ld      a, (hl)
    inc     hl
    or      (hl)
    inc     hl
    or      (hl)
    jr      z, ___mulsf3_a_zero
___mulsf3_a_up:
    bit     7, (hl)
    jr      nz, ___mulsf3_a_ready
    dec     de
    dec     hl
    dec     hl
    sla     (hl)
    inc     hl
    rl      (hl)
    inc     hl
    rl      (hl)
    jr      ___mulsf3_a_up
___mulsf3_a_zero:
    pop     hl
___mulsf3_b_zero:
    pop     de
___mulsf3_zero:
    pop     bc
    ld      a, h
    xor     b
___mulsf3_zero_sign:
    and     #0x80
    ld      h, a
    ld      l, #0
___mulsf3_low_zero:
    ld      de, #0
    jp      (iy)
___mulsf3_a_ready:
    inc     hl
    ld      a, (hl)
    pop     hl
    xor     h
    ld      h, a            ; sign of the result
    ; A negative sum of the exponents counts as 0.
    inc     d
    jr      nz, ___mulsf3_not_negative
    ld      e, d
    inc     d
___mulsf3_not_negative:
    dec     d
    ld      a, d
    rra
    ld      d, e
    ld      e, h
    jp      ___mulsf3_multiply
; Add B * C:D:E to A:H:L, then shift A:H:L:B right by 8 bits.
___mulsf3_byte:
    inc     b
    dec     b
    jr      z, ___mulsf3_byte_zero
    srl     b
#ifdef __OPTIMIZE_SIZE__
    ; Run the four steps below twice.
    call    ___mulsf3_steps4
___mulsf3_steps4:
#else
    jr      nc, ___mulsf3_no_add0
    add     hl, de
    adc     a, c
___mulsf3_no_add0:
    rra
    rr      h
    rr      l
    rr      b
    jr      nc, ___mulsf3_no_add1
    add     hl, de
    adc     a, c
___mulsf3_no_add1:
    rra
    rr      h
    rr      l
    rr      b
    jr      nc, ___mulsf3_no_add2
    add     hl, de
    adc     a, c
___mulsf3_no_add2:
    rra
    rr      h
    rr      l
    rr      b
    jr      nc, ___mulsf3_no_add3
    add     hl, de
    adc     a, c
___mulsf3_no_add3:
    rra
    rr      h
    rr      l
    rr      b
#endif
    jr      nc, ___mulsf3_no_add4
    add     hl, de
    adc     a, c
___mulsf3_no_add4:
    rra
    rr      h
    rr      l
    rr      b
    jr      nc, ___mulsf3_no_add5
    add     hl, de
    adc     a, c
___mulsf3_no_add5:
    rra
    rr      h
    rr      l
    rr      b
    jr      nc, ___mulsf3_no_add6
    add     hl, de
    adc     a, c
___mulsf3_no_add6:
    rra
    rr      h
    rr      l
    rr      b
    jr      nc, ___mulsf3_no_add7
    add     hl, de
    adc     a, c
___mulsf3_no_add7:
    rra
    rr      h
    rr      l
    rr      b
    ret
___mulsf3_byte_zero:
    ld      b, l
    ld      l, h
    ld      h, a
    xor     a
    ret
