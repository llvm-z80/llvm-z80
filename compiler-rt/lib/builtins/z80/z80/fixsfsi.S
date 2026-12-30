; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___fixsfsi
    .globl  ___fixunssfsi
;===------------------------------------------------------------------------===;
;@ int32_t __fixsfsi(float a)
;@     ensures
;@         a != a ? result == 0
;@         : a >= 0x1p31f ? result == INT32_MAX
;@         : a < -0x1p31f ? result == INT32_MIN
;@         : result == (int32_t)a;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___fixsfsi:
    bit     7, h
    jr      nz, ___fixsfsi_neg
    call    ___fixunssfsi
    bit     7, h
    ret     z
    ; 2^31 or more
    ld      hl, #0x7FFF
    ld      de, #0xFFFF
    ret
___fixsfsi_neg:
    res     7, h
    call    ___fixunssfsi
    bit     7, h
    jr      z, ___fixsfsi_negate
    ld      hl, #0x8000
    ld      d, l
    ld      e, l
    ret
___fixsfsi_negate:
    xor     a
    sub     e
    ld      e, a
    ld      a, #0
    sbc     a, d
    ld      d, a
    ld      a, #0
    sbc     a, l
    ld      l, a
    sbc     a, a
    sub     h
    ld      h, a
    ret
;===------------------------------------------------------------------------===;
;@ uint32_t __fixunssfsi(float a)
;@     ensures
;@         a != a || a <= 0 ? result == 0
;@         : a >= 0x1p32f ? result == UINT32_MAX
;@         : result == (uint32_t)a;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___fixunssfsi:
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    jr      c, ___fixunssfsi_zero       ; negative
    ld      b, a                        ; exponent
    ld      a, #158
    sub     b
    jr      c, ___fixunssfsi_large
    cp      #32
    jr      nc, ___fixunssfsi_zero
    ; Shift the significand, at the top of H:L:D:E, right by A bits.
    ld      h, l
    set     7, h            ; implicit bit
    ld      l, d
    ld      d, e
    ld      e, #0
___fixunssfsi_byte:
    sub     #8
    jr      c, ___fixunssfsi_bits
    ld      e, d
    ld      d, l
    ld      l, h
    ld      h, #0
    jr      ___fixunssfsi_byte
___fixunssfsi_bits:
    cp      #-3
    jr      nc, ___fixunssfsi_left
    add     a, #8
    ret     z
    ld      b, a
___fixunssfsi_bit:
    srl     h
    rr      l
    rr      d
    rr      e
    djnz    ___fixunssfsi_bit
    ret
___fixunssfsi_left:
    ; For 5 bits or more, move one byte down and shift left.
    neg
    ld      b, a
    ld      a, e
    ld      e, d
    ld      d, l
    ld      l, h
    ld      h, #0
___fixunssfsi_left_bit:
    add     a, a
    rl      e
    rl      d
    adc     hl, hl
    djnz    ___fixunssfsi_left_bit
    ret
___fixunssfsi_large:
    inc     b
    ld      a, #0xFF
    jr      nz, ___fixunssfsi_fill
    ld      a, l
    add     a, a
    or      d
    or      e
    ld      a, #0xFF
    jr      z, ___fixunssfsi_fill       ; infinity
___fixunssfsi_zero:
    xor     a
___fixunssfsi_fill:
    ld      h, a
    ld      l, a
    ld      d, a
    ld      e, a
    ret
