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
    jp      nc, ___mulsf3_special
    ld      a, l
    dec     a
    cp      #254
    jp      nc, ___mulsf3_special
    ld      a, h
    add     a, l
    ld      l, a
    ld      a, #0
    adc     a, a
    ld      h, a            ; HL = sum of the exponents
___mulsf3_multiply:
    ; E:B:C = a and the stack = b, both shifted up to the implicit bit
    push    hl
    ld      d, e
    set     7, d            ; D:B:C = a
    ldhl    sp, #6
    set     7, (hl)
    dec     hl
    dec     hl
    ld      e, (hl)
    xor     a
    ld      h, a
    ld      l, a
    call    ___mulsf3_byte
    ; Swap the low product byte for the next byte of b.
    push    hl
    ldhl    sp, #6
    ld      (hl), e
    inc     hl
    ld      e, (hl)
    pop     hl
    call    ___mulsf3_byte
    push    hl
    ldhl    sp, #7
    ld      (hl), e
    inc     hl
    ld      e, (hl)
    pop     hl
    call    ___mulsf3_byte
    ; Shift the product A:H:L:E left until its leading 1 falls out.
    ld      d, #131
___mulsf3_normalize:
    dec     d
    sla     e
    rl      l
    rl      h
    rla
    jr      nc, ___mulsf3_normalize
    ; Product = 1.EBC, with the round bit in bit 0 of C and sticky bits in D
    ld      b, h
    ld      c, l
    ld      l, e
    ld      e, a
    ld      a, d
    ld      d, l
    pop     hl
    add     a, l
    ld      l, a
    ld      a, h
    adc     a, #-1
    ld      h, a            ; HL = exponent of the result
    jr      nz, ___mulsf3_range
    ld      a, l
    or      a
    jr      z, ___mulsf3_subnormal
    inc     a
    jr      z, ___mulsf3_infinity
___mulsf3_tie:
    ; On a tie, clear the round bit if the bit above it is even.
    ld      a, d
    ld      d, l            ; exponent
    or      a
    jr      nz, ___mulsf3_pack
    ldhl    sp, #2
    ld      a, (hl+)
    or      (hl)
    jr      nz, ___mulsf3_pack
    bit     1, c
    jr      nz, ___mulsf3_pack
    res     0, c
___mulsf3_pack:
    ldhl    sp, #5
    sla     (hl)
    ld      a, d
    rra
    ld      d, a
    rr      e
    rr      b
    rr      c
    jr      nc, ___mulsf3_done
    inc     c
    jr      nz, ___mulsf3_done
    inc     b
    jr      nz, ___mulsf3_done
    inc     de
___mulsf3_done:
    pop     hl
    add     sp, #4
    jp      (hl)
___mulsf3_range:
    add     a, a
    jr      nc, ___mulsf3_infinity
___mulsf3_subnormal:
    ; Shift right by 1 - HL bits and collect the lost bits in D.
    ld      a, #1
    sub     l
    cp      #25
    jr      nc, ___mulsf3_zero
    ld      l, a
    scf
___mulsf3_down:
    rr      e
    rr      b
    rr      c
    jr      nc, ___mulsf3_down_exact
    set     0, d
___mulsf3_down_exact:
    or      a
    dec     l
    jr      nz, ___mulsf3_down
    jr      ___mulsf3_tie
___mulsf3_special:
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
    ld      a, h
    inc     a
    jr      nz, ___mulsf3_a_finite
    ld      a, e
    add     a, a
    or      b
    or      c
    jr      nz, ___mulsf3_nan
    ld      a, l
    or      d
    jr      z, ___mulsf3_nan    ; infinity * 0
    inc     l
    jr      nz, ___mulsf3_infinity
    ld      a, d
    or      a
    jr      z, ___mulsf3_infinity
___mulsf3_nan:
    ld      de, #0x7FC0
    jr      ___mulsf3_low_zero
___mulsf3_a_finite:
    ld      a, l
    inc     a
    jr      nz, ___mulsf3_b_finite
    or      d
    jr      nz, ___mulsf3_nan
    or      h
    or      e
    or      b
    or      c
    jr      z, ___mulsf3_nan    ; 0 * infinity
___mulsf3_infinity:
    ldhl    sp, #5
    ld      a, (hl)
    or      #0x7F
    ld      d, a
    ld      e, #0x80
___mulsf3_low_zero:
    ld      bc, #0
    jr      ___mulsf3_done
___mulsf3_b_finite:
    ld      a, h
    or      e
    or      b
    or      c
    jr      z, ___mulsf3_zero
    ld      a, l
    or      d
    jr      nz, ___mulsf3_nonzero
___mulsf3_zero:
    ldhl    sp, #5
    ld      a, (hl)
    and     #0x80
    ld      d, a
    ld      e, #0
    jr      ___mulsf3_low_zero
___mulsf3_nonzero:
    ; The exponent of a subnormal counts as 1.
    ld      a, h
    or      a
    jr      z, ___mulsf3_a_subnormal
    set     7, e
    dec     h
___mulsf3_a_subnormal:
    inc     h
    ld      a, l
    or      a
    jr      nz, ___mulsf3_b_normal
    ; Shift b up to the implicit bit and count in D.
    push    hl
    ld      d, #0
___mulsf3_b_up:
    inc     d
    ldhl    sp, #4
    sla     (hl)
    inc     hl
    rl      (hl)
    inc     hl
    rl      (hl)
    bit     7, (hl)
    jr      z, ___mulsf3_b_up
    pop     hl
    ld      a, h
    inc     a
    sub     d
    ld      l, a
    sbc     a, a
    jr      ___mulsf3_a_up
___mulsf3_b_normal:
    ld      a, h
    add     a, l
    ld      l, a
    ld      a, #0
    adc     a, a
___mulsf3_a_up:
    ld      h, a
___mulsf3_a_shift:
    bit     7, e
    jp      nz, ___mulsf3_multiply
    dec     hl
    sla     c
    rl      b
    rl      e
    jr      ___mulsf3_a_shift
___mulsf3_byte:
    ; Add E * D:B:C to A:H:L, then shift A:H:L:E right by 8 bits.
    inc     e
    dec     e
    jr      z, ___mulsf3_byte_zero
    srl     e
#ifdef __OPTIMIZE_SIZE__
    ; Run the four steps below twice.
    call    ___mulsf3_steps4
___mulsf3_steps4:
#else
    jr      nc, ___mulsf3_no_add0
    add     hl, bc
    adc     a, d
___mulsf3_no_add0:
    rra
    rr      h
    rr      l
    rr      e
    jr      nc, ___mulsf3_no_add1
    add     hl, bc
    adc     a, d
___mulsf3_no_add1:
    rra
    rr      h
    rr      l
    rr      e
    jr      nc, ___mulsf3_no_add2
    add     hl, bc
    adc     a, d
___mulsf3_no_add2:
    rra
    rr      h
    rr      l
    rr      e
    jr      nc, ___mulsf3_no_add3
    add     hl, bc
    adc     a, d
___mulsf3_no_add3:
    rra
    rr      h
    rr      l
    rr      e
#endif
    jr      nc, ___mulsf3_no_add4
    add     hl, bc
    adc     a, d
___mulsf3_no_add4:
    rra
    rr      h
    rr      l
    rr      e
    jr      nc, ___mulsf3_no_add5
    add     hl, bc
    adc     a, d
___mulsf3_no_add5:
    rra
    rr      h
    rr      l
    rr      e
    jr      nc, ___mulsf3_no_add6
    add     hl, bc
    adc     a, d
___mulsf3_no_add6:
    rra
    rr      h
    rr      l
    rr      e
    jr      nc, ___mulsf3_no_add7
    add     hl, bc
    adc     a, d
___mulsf3_no_add7:
    rra
    rr      h
    rr      l
    rr      e
    ret
___mulsf3_byte_zero:
    ld      e, l
    ld      l, h
    ld      h, a
    xor     a
    ret
