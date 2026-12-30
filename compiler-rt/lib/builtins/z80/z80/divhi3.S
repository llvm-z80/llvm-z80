; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___divhi3
;===------------------------------------------------------------------------===;
;@ int16_t __divhi3(int16_t a, int16_t b)
;@     requires
;@         b != 0;
;@         !(a == INT16_MIN && b == -1);
;@     ensures
;@         result == a / b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___divhi3:
    bit     7, h
    jr      nz, ___divhi3_a_neg
    bit     7, d
    jp      z, ___udivhi3       ; neither negative
    ; Make divisor positive
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
___divhi3_neg_quot:
    call    ___udivhi3      ; DE = |quotient|
    ; Negate quotient
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    ret
___divhi3_a_neg:
    ; Make dividend positive
    xor     a
    sub     l
    ld      l, a
    sbc     a, a
    sub     h
    ld      h, a
    bit     7, d
    jr      z, ___divhi3_neg_quot
    ; Make divisor positive
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    jp      ___udivhi3      ; both negative: positive result
