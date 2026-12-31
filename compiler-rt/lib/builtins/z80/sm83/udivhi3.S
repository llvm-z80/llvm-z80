; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___udivhi3
    .globl  ___udivmodhi4
;===------------------------------------------------------------------------===;
;@ uint16_t __udivmodhi4(uint16_t a, uint16_t b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a / b;
;@         DE == a % b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___udivhi3:
___udivmodhi4:
    ld      a, e
    sub     c
    ld      a, d
    sbc     a, b
    jr      c, ___udivhi3_zero  ; a < b
    ld      a, b
    or      a
    jr      nz, ___udivhi3_word ; b >= 256
#ifdef __OPTIMIZE_SIZE__
    ; A = remainder, HL = dividend, then quotient
    ld      b, #8
    ld      a, d
    cp      c
    jr      c, ___udivhi3_low
    ld      h, d
    ld      l, e
    xor     a
    ld      b, #16
    jr      ___udivhi3_byte
    ; The quotient is below 256, so the high byte of a is the first remainder.
___udivhi3_low:
    ld      h, e
    ld      l, #0
___udivhi3_byte:
    add     hl, hl
    rla
    jr      c, ___udivhi3_over
    cp      c
    jr      c, ___udivhi3_next
___udivhi3_over:
    sub     c
    inc     l
___udivhi3_next:
    dec     b
    jr      nz, ___udivhi3_byte
    ld      e, a
    ld      d, b            ; DE = remainder
    ld      b, h
    ld      c, l            ; BC = quotient
    ret
#else
    bit     7, c
    jr      nz, ___udivhi3_mid  ; 128 <= b < 256
    ; A = remainder, HL = dividend, then quotient
    ld      a, d
    cp      c
    jr      c, ___udivhi3_low
    ld      h, d
    ld      l, e
    xor     a
    ld      b, #8
    jr      ___udivhi3_byte
    ; The quotient is below 256, so the high byte of a is the first remainder.
___udivhi3_low:
    ld      h, e
    ld      l, #0
    ld      b, #4
___udivhi3_byte:
    add     hl, hl
    rla
    cp      c
    jr      c, ___udivhi3_byte0
    sub     c
    inc     l
___udivhi3_byte0:
    add     hl, hl
    rla
    cp      c
    jr      c, ___udivhi3_byte1
    sub     c
    inc     l
___udivhi3_byte1:
    dec     b
    jr      nz, ___udivhi3_byte
    ld      e, a
    ld      d, b            ; DE = remainder
    ld      b, h
    ld      c, l            ; BC = quotient
    ret
___udivhi3_mid:
    ld      h, d
    ld      l, e
    ld      a, d
    sub     c
    jr      c, ___udivhi3_long
    ld      h, a            ; the high byte of the quotient is 1
    call    ___udivhi3_long
    inc     b
    ret
#endif
    ; The quotient is below 256 here too.
    ; D:H = remainder, L = dividend, then quotient.
___udivhi3_word:
    ld      h, d
    ld      l, e
___udivhi3_long:
    ld      d, #0
    ld      e, #8
___udivhi3_wide:
    add     hl, hl
    rl      d
    ld      a, h
    sub     c
    ld      a, d
    sbc     a, b
    jr      c, ___udivhi3_wide0
    ld      d, a
    ld      a, h
    sub     c
    ld      h, a
    inc     l
___udivhi3_wide0:
    dec     e
    jr      nz, ___udivhi3_wide
    ld      e, h
    ld      c, l
    ld      b, #0
    ret
___udivhi3_zero:
    ld      bc, #0
    ret
