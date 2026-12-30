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
    bit     7, d
    jr      nz, ___fixsfsi_neg
    call    ___fixunssfsi
    bit     7, d
    ret     z
    ; 2^31 or more
    ld      bc, #0xFFFF
    ld      de, #0x7FFF
    ret
___fixsfsi_neg:
    res     7, d
    call    ___fixunssfsi
    bit     7, d
    jr      z, ___fixsfsi_negate
    ld      de, #0x8000
    ld      b, e
    ld      c, e
    ret
___fixsfsi_negate:
    xor     a
    sub     c
    ld      c, a
    ld      a, #0
    sbc     a, b
    ld      b, a
    ld      a, #0
    sbc     a, e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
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
    ld      a, e
    add     a, a
    ld      a, d
    adc     a, a
    jr      c, ___fixunssfsi_zero       ; negative
    ld      l, a                        ; exponent
    ld      a, #158
    sub     l
    jr      c, ___fixunssfsi_large
    cp      #32
    jr      nc, ___fixunssfsi_zero
    ; Shift the significand, at the top of D:E:B:C, right by A bits.
    ld      d, e
    set     7, d            ; implicit bit
    ld      e, b
    ld      b, c
    ld      c, #0
___fixunssfsi_byte:
    sub     #8
    jr      c, ___fixunssfsi_bits
    ld      c, b
    ld      b, e
    ld      e, d
    ld      d, #0
    jr      ___fixunssfsi_byte
___fixunssfsi_bits:
    cp      #-3
    jr      nc, ___fixunssfsi_left
    add     a, #8
    ret     z
___fixunssfsi_bit:
    srl     d
    rr      e
    rr      b
    rr      c
    dec     a
    jr      nz, ___fixunssfsi_bit
    ret
___fixunssfsi_left:
    ; For 5 bits or more, move one byte down and shift left.
    ld      l, a
    ld      a, c
    ld      c, b
    ld      b, e
    ld      e, d
    ld      d, #0
___fixunssfsi_left_bit:
    add     a, a
    rl      c
    rl      b
    rl      e
    rl      d
    inc     l
    jr      nz, ___fixunssfsi_left_bit
    ret
___fixunssfsi_large:
    inc     l
    ld      a, #0xFF
    jr      nz, ___fixunssfsi_fill
    ld      a, e
    add     a, a
    or      b
    or      c
    ld      a, #0xFF
    jr      z, ___fixunssfsi_fill       ; infinity
___fixunssfsi_zero:
    xor     a
___fixunssfsi_fill:
    ld      b, a
    ld      c, a
    ld      d, a
    ld      e, a
    ret
