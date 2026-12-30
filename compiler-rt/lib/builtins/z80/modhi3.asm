; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___modhi3
;===------------------------------------------------------------------------===;
;@ int16_t __modhi3(int16_t a, int16_t b)
;@     requires
;@         b != 0;
;@         !(a == INT16_MIN && b == -1);
;@     ensures
;@         result == a % b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___modhi3:
    bit     7, d
    jr      z, ___modhi3_b_pos
    ; Make divisor positive
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
___modhi3_b_pos:
    bit     7, h
    jp      z, ___umodhi3       ; dividend not negative
    ; Make dividend positive
    xor     a
    sub     l
    ld      l, a
    sbc     a, a
    sub     h
    ld      h, a
    call    ___udivmodhi4       ; HL = |remainder|
    ; DE = -HL
    xor     a
    sub     l
    ld      e, a
    sbc     a, a
    sub     h
    ld      d, a
    ret
