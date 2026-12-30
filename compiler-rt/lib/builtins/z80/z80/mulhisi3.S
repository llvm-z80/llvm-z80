; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___mulhisi3
;===------------------------------------------------------------------------===;
;@ int32_t __mulhisi3(int16_t a, int16_t b)
;@     ensures
;@         result == (int32_t)a * b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___mulhisi3:
    bit     7, h
    jr      nz, ___mulhisi3_a_neg
    bit     7, d
    jp      z, ___umulhisi3     ; neither negative
    ; b = -b
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
___mulhisi3_negate:
    call    ___umulhi3
    ; HL:DE = -DE:HL
    ex      de, hl
    xor     a
    sub     e
    ld      e, a
    ld      a, #0
    sbc     a, d
    ld      d, a
    ld      a, #0
    sbc     a, l
    ld      l, a
    ld      a, #0
    sbc     a, h
    ld      h, a
    ret
___mulhisi3_a_neg:
    ; a = -a
    xor     a
    sub     l
    ld      l, a
    sbc     a, a
    sub     h
    ld      h, a
    bit     7, d
    jr      z, ___mulhisi3_negate
    ; b = -b
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    jp      ___umulhisi3        ; both negative: positive result
