; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___umodqi3
;===------------------------------------------------------------------------===;
;@ uint8_t __umodqi3(uint8_t a, uint8_t b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a % b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___umodqi3:
    cp      l
    ret     c               ; a < b
    ; A:D = a << 4, the state after four steps if no step subtracts
    ld      h, a
    rlca
    rlca
    rlca
    rlca
    ld      c, a
    and     #0xF0
    ld      d, a
    ld      a, c
    and     #0x0F
    cp      l
    jr      c, ___umodqi3_low4
    ; A = remainder, D = dividend
    ld      d, h
    xor     a
    sla     d
    rla
    cp      l
    jr      c, ___umodqi3_0
    sub     l
___umodqi3_0:
    sla     d
    rla
    cp      l
    jr      c, ___umodqi3_1
    sub     l
___umodqi3_1:
    sla     d
    rla
    cp      l
    jr      c, ___umodqi3_2
    sub     l
___umodqi3_2:
    sla     d
    rla
    cp      l
    jr      c, ___umodqi3_3
    sub     l
___umodqi3_3:
___umodqi3_low4:
    sla     d
    rla
    cp      l
    jr      c, ___umodqi3_4
    sub     l
___umodqi3_4:
    sla     d
    rla
    cp      l
    jr      c, ___umodqi3_5
    sub     l
___umodqi3_5:
    sla     d
    rla
    cp      l
    jr      c, ___umodqi3_6
    sub     l
___umodqi3_6:
    sla     d
    rla
    cp      l
    jr      c, ___umodqi3_7
    sub     l
___umodqi3_7:
    ret
