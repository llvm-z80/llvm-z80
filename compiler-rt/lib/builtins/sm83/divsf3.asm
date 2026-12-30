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
    ldhl    sp, #4
    ld      a, (hl+)
    add     a, a
    ld      a, (hl)
    adc     a, a
    push    af              ; exponent of b
    ld      a, d
    xor     (hl)
    ld      (hl), a         ; sign of the result
    pop     hl
    ld      l, h            ; L = exponent of b
    ld      a, e
    add     a, a
    ld      a, d
    adc     a, a
    ld      h, a            ; H = exponent of a
    dec     a
    cp      #254
    jp      nc, ___divsf3_special
    ld      a, l
    dec     a
    cp      #254
    jp      nc, ___divsf3_special
    ld      a, h
    sub     l
    ld      l, a
    sbc     a, a
    ld      h, a            ; HL = exponent difference
___divsf3_divide:
    ; E:B:C = a and the stack = b, both shifted up to the implicit bit
    push    hl
    push    bc
    ; D:B:C = -b, with D one too high
    ldhl    sp, #6
    ld      a, (hl+)
    cpl
    add     a, #1
    ld      c, a
    ld      a, (hl+)
    cpl
    adc     a, #0
    ld      b, a
    ld      a, (hl)
    cpl
    res     7, a                ; implicit bit
    adc     a, #1
    ld      d, a
    pop     hl
    ld      a, e
    or      #0x80               ; A:H:L = remainder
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
    ; Quotient = 1.EBC, with the round bit in bit 0 of C
    or      h
    or      l               ; sticky bits
    ld      c, e
    pop     de
    ld      b, e
    pop     de
    ld      d, a
    pop     hl
    ld      a, l
    add     a, a            ; carry = no borrow
    pop     hl
    ld      a, l
    adc     a, #126
    ld      l, a
    ld      a, h
    adc     a, #0
    ld      h, a            ; HL = exponent of the result
    jr      nz, ___divsf3_range
    ld      a, l
    or      a
    jr      z, ___divsf3_subnormal
    inc     a
    jr      z, ___divsf3_infinity
    ld      d, l
___divsf3_pack:
    ; D = exponent. The round bit is never a tie here.
    ldhl    sp, #5
    sla     (hl)
    ld      a, d
    rra
    ld      d, a
    rr      e
    rr      b
    rr      c
    jr      nc, ___divsf3_done
    inc     c
    jr      nz, ___divsf3_done
    inc     b
    jr      nz, ___divsf3_done
    inc     de
___divsf3_done:
    pop     hl
    add     sp, #4
    jp      (hl)
___divsf3_range:
    add     a, a
    jr      nc, ___divsf3_infinity
___divsf3_subnormal:
    ; Shift right by 1 - HL bits and collect the lost bits in D.
    ld      a, #1
    sub     l
    cp      #25
    jr      nc, ___divsf3_zero
    ld      l, a
    scf
___divsf3_down:
    rr      e
    rr      b
    rr      c
    jr      nc, ___divsf3_down_exact
    set     0, d
___divsf3_down_exact:
    or      a
    dec     l
    jr      nz, ___divsf3_down
    ; On a tie, clear the round bit if the bit above it is even.
    ld      a, d
    ld      d, l
    or      a
    jr      nz, ___divsf3_pack
    bit     1, c
    jr      nz, ___divsf3_pack
    res     0, c
    jr      ___divsf3_pack
___divsf3_special:
    ld      a, h
    inc     a
    jr      nz, ___divsf3_a_finite
    ld      a, e
    add     a, a
    or      b
    or      c
    jr      nz, ___divsf3_nan
    inc     l
    jr      nz, ___divsf3_infinity
___divsf3_nan:
    ld      de, #0x7FC0
    jr      ___divsf3_low_zero
___divsf3_a_finite:
    ; D = 0 if the significand bits of b are all zero
    push    hl
    ldhl    sp, #4
    ld      a, (hl+)
    or      (hl)
    inc     hl
    ld      d, (hl)
    sla     d
    or      d
    ld      d, a
    pop     hl
    ld      a, l
    inc     a
    jr      nz, ___divsf3_b_finite
    or      d
    jr      nz, ___divsf3_nan
___divsf3_zero:
    ldhl    sp, #5
    ld      a, (hl)
    and     #0x80
    ld      d, a
    ld      e, #0
    jr      ___divsf3_low_zero
___divsf3_infinity:
    ldhl    sp, #5
    ld      a, (hl)
    or      #0x7F
    ld      d, a
    ld      e, #0x80
___divsf3_low_zero:
    ld      bc, #0
    jr      ___divsf3_done
___divsf3_b_finite:
    ld      a, h
    or      a
    jr      nz, ___divsf3_a_normal
    ld      a, e
    or      b
    or      c
    jr      nz, ___divsf3_a_nonzero
    ld      a, l
    or      d
    jr      nz, ___divsf3_zero
    jr      ___divsf3_nan
___divsf3_a_nonzero:
    inc     h
    jr      ___divsf3_a_ready
___divsf3_a_normal:
    set     7, e
___divsf3_a_ready:
    ld      a, l
    or      a
    jr      nz, ___divsf3_b_normal
    or      d
    jr      z, ___divsf3_infinity
    ; Shift b up to the implicit bit and count in D.
    push    hl
    ld      d, #0
___divsf3_b_up:
    inc     d
    ldhl    sp, #4
    sla     (hl)
    inc     hl
    rl      (hl)
    inc     hl
    rl      (hl)
    bit     7, (hl)
    jr      z, ___divsf3_b_up
    pop     hl
    ld      a, h
    dec     a
    add     a, d
    ld      l, a
    ld      a, #0
    adc     a, a
    jr      ___divsf3_a_up
___divsf3_b_normal:
    ld      a, h
    sub     l
    ld      l, a
    sbc     a, a
___divsf3_a_up:
    ld      h, a
___divsf3_a_shift:
    bit     7, e
    jp      nz, ___divsf3_divide
    dec     hl
    sla     c
    rl      b
    rl      e
    jr      ___divsf3_a_shift
; Shift quotient bits into E until a 1 falls out of its top.
; Remainder A:H:L, D:B:C = minus the divisor, with D one too high.
___divsf3_no_borrow:
    rl      e
    ret     c
___divsf3_shift:
    add     hl, hl
    rla
    jr      c, ___divsf3_overflow
___divsf3_try:
    add     a, d
    jr      nc, ___divsf3_too_small
    add     hl, bc
    jr      c, ___divsf3_no_borrow
    add     a, #-1          ; borrow, no carry if A was 0
    jr      c, ___divsf3_no_borrow
    ; The top bytes are equal and the low bytes are too small: undo.
    ld      a, l
    sub     c
    ld      l, a
    ld      a, h
    sbc     a, b
    ld      h, a
    xor     a
___divsf3_too_small:
    sub     d
    sla     e
    jr      nc, ___divsf3_shift
    ret
___divsf3_overflow:
    add     a, d
    add     hl, bc
    jr      c, ___divsf3_no_borrow
    dec     a
    scf
    jr      ___divsf3_no_borrow
