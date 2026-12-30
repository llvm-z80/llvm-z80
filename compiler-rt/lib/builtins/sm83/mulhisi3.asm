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
    bit     7, d
    jr      nz, ___mulhisi3_a_neg
    bit     7, b
    jp      z, ___umulhisi3     ; neither negative
    ; b = -b
    xor     a
    sub     c
    ld      c, a
    sbc     a, a
    sub     b
    ld      b, a
___mulhisi3_negate:
    call    ___umulhisi3
    ; DE:BC = -DE:BC
    xor     a
    sub     c
    ld      c, a
    ld      a, #0
    sbc     a, b
    ld      b, a
    ld      a, #0
    sbc     a, e
    ld      e, a
    ld      a, #0
    sbc     a, d
    ld      d, a
    ret
___mulhisi3_a_neg:
    ; a = -a
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    bit     7, b
    jr      z, ___mulhisi3_negate
    ; b = -b
    xor     a
    sub     c
    ld      c, a
    sbc     a, a
    sub     b
    ld      b, a
    jp      ___umulhisi3        ; both negative: positive result
