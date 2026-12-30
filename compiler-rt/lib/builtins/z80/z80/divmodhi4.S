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
;@         (int16_t)HL == a % b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___divmodhi4:
    bit     7, h
    jr      z, ___divmodhi4_a_pos
    ; Make dividend positive
    xor     a
    sub     l
    ld      l, a
    sbc     a, a
    sub     h
    ld      h, a
    call    ___divmodhi4_a_pos
    ; Negate remainder
    xor     a
    sub     l
    ld      l, a
    sbc     a, a
    sub     h
    ld      h, a
    jr      ___divmodhi4_neg_quot
___divmodhi4_a_pos:
    bit     7, d
    jp      z, ___udivmodhi4    ; neither negative
    ; Make divisor positive
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    call    ___udivmodhi4
___divmodhi4_neg_quot:
    ; Negate quotient
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    ret
