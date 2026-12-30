; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___divsf3
;===------------------------------------------------------------------------===;
;@ float __divsf3(float a, float b)
;@     ensures
;@         same(result, a / b);
;@         !__builtin_issignaling(result);
;@     tests
;@         samples 100000000;
;===------------------------------------------------------------------------===;
___divsf3:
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
    jp      nc, ___divsf3_special
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a            ; exponent of b
    dec     a
    cp      #254
    jp      nc, ___divsf3_special
    cpl
    add     a, d
    ld      d, a
___divsf3_divide:
    ; Exponent difference = D, minus 256 if carry is clear
    rr      e
    ; D:B:C = -b, with D one too high
    xor     a
    sub     c
    ld      c, a
    ld      a, #0
    sbc     a, b
    ld      b, a
    ld      a, l
    cpl
    res     7, a            ; implicit bit
    ccf
    adc     a, #1
    ; Keep the exponent on the stack and set A:H:L = a.
    pop     hl
    ex      de, hl
    ex      (sp), hl
    set     7, l                ; implicit bit
    ld      h, a
    ld      a, l
    ex      de, hl
    ld      e, #1
    call    ___divsf3_try
    push    de                  ; bit 7 of E = no borrow from the exponent
    call    ___divsf3_shift     ; drops the leading 1 of the quotient
    push    de
    ld      e, #1
    call    ___divsf3_shift
    push    de
    ld      e, #1
    call    ___divsf3_shift
    ; Quotient = 1.LDE, with the round bit in bit 0 of E and sticky bits in H
    or      h
    or      l
    pop     bc
    ld      d, c
    pop     hl
    ld      h, a
    pop     bc
    rl      c               ; carry = no borrow
    pop     bc
    ld      a, b
    adc     a, #126
    ld      b, a            ; exponent of the result, if in range
    sbc     a, a
    xor     c
    jp      p, ___divsf3_range
    ld      a, b
    dec     a
    cp      #254
    jr      nc, ___divsf3_edge
___divsf3_pack:
    ; B = exponent, bit 6 of C = sign. The round bit is never a tie here.
    ld      a, c
    add     a, a
    add     a, a
    ld      a, b
    rra
    ld      h, a
    rr      l
    rr      d
    rr      e
    jr      nc, ___divsf3_done
    inc     e
    jr      nz, ___divsf3_done
    inc     d
    jr      nz, ___divsf3_done
    inc     hl
___divsf3_done:
    jp      (iy)
___divsf3_edge:
    inc     a
    jr      z, ___divsf3_subnormal
    jr      ___divsf3_overflow
___divsf3_range:
    bit     7, c
    jr      z, ___divsf3_subnormal
___divsf3_overflow:
    ld      a, c
    add     a, a
    jr      ___divsf3_infinity_sign
___divsf3_subnormal:
    ; Shift right by 1 - B bits and collect the lost bits in H.
    ld      a, #1
    sub     b
    cp      #25
    jr      nc, ___divsf3_underflow
    ld      b, a
    scf
___divsf3_down:
    rr      l
    rr      d
    rr      e
    jr      nc, ___divsf3_down_exact
    set     0, h
___divsf3_down_exact:
    or      a
    djnz    ___divsf3_down
    ; On a tie, clear the round bit if the bit above it is even.
    ld      a, h
    or      a
    jr      nz, ___divsf3_pack
    bit     1, e
    jr      nz, ___divsf3_pack
    res     0, e
    jr      ___divsf3_pack
___divsf3_underflow:
    ld      a, c
    add     a, a
    jp      ___divsf3_zero_sign
___divsf3_special:
    pop     de
    ; HL:BC = b and (SP):DE = a
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    inc     a
    jr      nz, ___divsf3_b_finite
    ld      a, l
    add     a, a
    or      b
    or      c
    jr      nz, ___divsf3_nan
    ex      (sp), hl
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    inc     a
    jr      nz, ___divsf3_zero
___divsf3_nan:
    pop     bc
    ld      hl, #0x7FC0
    jr      ___divsf3_low_zero
___divsf3_b_finite:
    ex      (sp), hl
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    inc     a
    jr      nz, ___divsf3_a_finite
    ld      a, l
    add     a, a
    or      d
    or      e
    jr      nz, ___divsf3_nan
___divsf3_infinity:
    pop     bc
    ld      a, h
    xor     b
___divsf3_infinity_sign:
    or      #0x7F
    ld      h, a
    ld      l, #0x80
    jr      ___divsf3_low_zero
___divsf3_a_finite:
    dec     a
    jr      z, ___divsf3_a_subnormal
    set     7, l
    dec     a
___divsf3_a_subnormal:
    inc     a               ; the exponent of a subnormal counts as 1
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
    jr      z, ___divsf3_b_zero
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    jr      z, ___divsf3_b_subnormal
    ld      d, a
    ld      a, e
    sub     d
    ld      e, a
    sbc     a, a
    ld      d, a
    jr      ___divsf3_b_ready
___divsf3_b_subnormal:
    dec     de
___divsf3_b_up:
    inc     de
    sla     c
    rl      b
    rl      l
    bit     7, l
    jr      z, ___divsf3_b_up
___divsf3_b_ready:
    push    hl
    ld      hl, #2
    add     hl, sp
    ld      a, (hl)
    inc     hl
    or      (hl)
    inc     hl
    or      (hl)
    jr      z, ___divsf3_a_zero
___divsf3_a_up:
    bit     7, (hl)
    jr      nz, ___divsf3_a_ready
    dec     de
    dec     hl
    dec     hl
    sla     (hl)
    inc     hl
    rl      (hl)
    inc     hl
    rl      (hl)
    jr      ___divsf3_a_up
___divsf3_a_zero:
    pop     hl
    pop     de
___divsf3_zero:
    pop     bc
    ld      a, h
    xor     b
___divsf3_zero_sign:
    and     #0x80
    ld      h, a
    ld      l, #0
___divsf3_low_zero:
    ld      de, #0
    jp      (iy)
___divsf3_b_zero:
    pop     de
    ex      (sp), hl
    ld      a, l
    or      d
    or      e
    jr      nz, ___divsf3_infinity
    jr      ___divsf3_nan
___divsf3_a_ready:
    inc     hl
    ld      a, (hl)
    pop     hl
    xor     h
    ld      h, a            ; sign of the result
    ; Limit the exponent difference to -256..255.
    ld      a, d
    add     a, a
    sbc     a, a
    cp      d
    jr      z, ___divsf3_in_range
    cpl
    ld      e, a
___divsf3_in_range:
    ld      a, d
    ld      d, e
    ld      e, h
    cpl
    add     a, a
    jp      ___divsf3_divide
; Shift quotient bits into E until a 1 falls out of its top.
; Remainder A:H:L, D:B:C = minus the divisor, with D one too high.
___divsf3_no_borrow:
    rl      e
    ret     c
___divsf3_shift:
    add     hl, hl
    rla
    jr      c, ___divsf3_too_big
___divsf3_try:
    add     a, d
    jr      nc, ___divsf3_too_small
    add     hl, bc
    jr      c, ___divsf3_no_borrow
    add     a, #-1          ; borrow, no carry if A was 0
    jr      c, ___divsf3_no_borrow
    ; The top bytes are equal and the low bytes are too small: undo.
    or      a
    sbc     hl, bc
    xor     a
___divsf3_too_small:
    sub     d
    sla     e
    jp      nc, ___divsf3_shift
    ret
___divsf3_too_big:
    add     a, d
    add     hl, bc
    jr      c, ___divsf3_no_borrow
    dec     a
    scf
    jr      ___divsf3_no_borrow
