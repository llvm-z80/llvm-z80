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
    ; Make divisor positive: its sign does not affect the result
    bit     7, b
    jr      z, ___modhi3_b_pos
    xor     a
    sub     c
    ld      c, a
    sbc     a, a
    sub     b
    ld      b, a
___modhi3_b_pos:
    bit     7, d
    jp      z, ___umodhi3       ; dividend not negative
    ; Make dividend positive
    xor     a
    sub     e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    call    ___udivmodhi4       ; DE = |remainder|
    ; BC = -DE
    xor     a
    sub     e
    ld      c, a
    sbc     a, a
    sub     d
    ld      b, a
    ret
