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
;@         HL == a % b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___udivhi3:
___udivmodhi4:
    ld      a, l
    sub     e
    ld      a, h
    sbc     a, d
    jr      c, ___udivhi3_zero  ; a < b
    ld      a, d
    or      a
    jr      nz, ___udivhi3_word ; b >= 256
#ifdef __OPTIMIZE_SIZE__
    ; A = remainder, HL = dividend, then quotient
    ld      b, #8
    ld      a, h
    cp      e
    jr      c, ___udivhi3_low
    xor     a
    ld      b, #16
    jr      ___udivhi3_byte
    ; The quotient is below 256, so the high byte of a is the first remainder.
___udivhi3_low:
    ld      h, l
    ld      l, d
___udivhi3_byte:
    add     hl, hl
    rla
    jr      c, ___udivhi3_over
    cp      e
    jr      c, ___udivhi3_next
___udivhi3_over:
    sub     e
    inc     l
___udivhi3_next:
    djnz    ___udivhi3_byte
    ld      e, a
    ex      de, hl          ; DE = quotient, HL = remainder
    ret
    ; The quotient is below 256 here too. HL = remainder, A = dividend, then the
    ; quotient inverted: the carry after each step is set if it did not subtract.
___udivhi3_word:
    ld      a, l
    ld      l, h
    ld      h, #0
    ld      b, #8
___udivhi3_wide:
    rla
    adc     hl, hl
    sbc     hl, de
    jr      nc, ___udivhi3_wide0
    add     hl, de
___udivhi3_wide0:
    djnz    ___udivhi3_wide
    rla
    cpl
    ld      e, a
    ld      d, b
    ret
___udivhi3_zero:
    ld      de, #0
    ret
#else
    bit     7, e
    jr      nz, ___udivhi3_mid  ; 128 <= b < 256
    ; A = remainder, HL = dividend, then quotient
    ld      a, h
    cp      e
    jr      c, ___udivhi3_low
    xor     a
    ld      b, #8
    jr      ___udivhi3_byte
    ; The quotient is below 256, so the high byte of a is the first remainder.
___udivhi3_low:
    ld      h, l
    ld      l, #0
    ld      b, #4
___udivhi3_byte:
    add     hl, hl
    rla
    cp      e
    jr      c, ___udivhi3_byte0
    sub     e
    inc     l
___udivhi3_byte0:
    add     hl, hl
    rla
    cp      e
    jr      c, ___udivhi3_byte1
    sub     e
    inc     l
___udivhi3_byte1:
    djnz    ___udivhi3_byte
    ld      e, a
    ex      de, hl          ; DE = quotient, HL = remainder
    ret
    ; The quotient is below 256 here too. HL = remainder, A = dividend, then the
    ; quotient inverted: the carry after each step is set if it did not subtract.
___udivhi3_word:
    ld      a, l
    ld      l, h
    ld      h, #0
    ld      b, #4
___udivhi3_wide:
    rla
    adc     hl, hl
    sbc     hl, de
    jr      nc, ___udivhi3_wide0
    add     hl, de
___udivhi3_wide0:
    rla
    adc     hl, hl
    sbc     hl, de
    jr      nc, ___udivhi3_wide1
    add     hl, de
___udivhi3_wide1:
    djnz    ___udivhi3_wide
    rla
    cpl
    ld      e, a
    ld      d, #0
    ret
___udivhi3_zero:
    ld      de, #0
    ret
___udivhi3_mid:
    ld      a, h
    sub     e
    jr      c, ___udivhi3_word
    ld      h, a            ; the high byte of the quotient is 1
    call    ___udivhi3_word
    inc     d
    ret
#endif
