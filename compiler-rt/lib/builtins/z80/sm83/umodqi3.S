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
    cp      e
    ret     c               ; a < b
#ifdef __OPTIMIZE_SIZE__
    ; A = remainder, D = dividend
    ld      d, a
    xor     a
    ld      b, #4
___umodqi3_loop:
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_0
    sub     e
___umodqi3_0:
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_1
    sub     e
___umodqi3_1:
    dec     b
    jr      nz, ___umodqi3_loop
#else
    ; A:D = a << 4, the state after four steps if no step subtracts
    ld      h, a
    swap    a
    ld      l, a
    and     #0xF0
    ld      d, a
    xor     l
    cp      e
    jr      c, ___umodqi3_low4
    ; A = remainder, D = dividend
    ld      d, h
    xor     a
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_0
    sub     e
___umodqi3_0:
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_1
    sub     e
___umodqi3_1:
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_2
    sub     e
___umodqi3_2:
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_3
    sub     e
___umodqi3_3:
___umodqi3_low4:
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_4
    sub     e
___umodqi3_4:
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_5
    sub     e
___umodqi3_5:
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_6
    sub     e
___umodqi3_6:
    sla     d
    rla
    cp      e
    jr      c, ___umodqi3_7
    sub     e
___umodqi3_7:
#endif
    ret
