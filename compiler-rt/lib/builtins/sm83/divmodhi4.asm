; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___divmodhi4
;===------------------------------------------------------------------------===;
;@ int16_t __divmodhi4(int16_t a, int16_t b)
;@     requires
;@         b != 0;
;@         !(a == INT16_MIN && b == -1);
;@     ensures
;@         result == a / b;
;@         (int16_t)DE == a % b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___divmodhi4:
    bit     7, d
    jr      nz, ___divmodhi4_a_neg
___divmodhi4_a_pos:
    bit     7, b
    jp      z, ___udivmodhi4    ; neither negative
    ; Make divisor positive
    xor     a
    sub     c
    ld      c, a
    sbc     a, a
    sub     b
    ld      b, a
    call    ___udivmodhi4
___divmodhi4_neg_quot:
    ; Negate quotient
    xor     a
    sub     c
    ld      c, a
    sbc     a, a
    sub     b
    ld      b, a
    ret
___divmodhi4_a_neg:
    ; Divide -a by b, then negate both results
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    call    ___divmodhi4_a_pos
    ; Negate remainder
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    jr      ___divmodhi4_neg_quot
