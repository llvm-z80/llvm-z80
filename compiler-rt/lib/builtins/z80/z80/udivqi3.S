; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___udivqi3
;===------------------------------------------------------------------------===;
;@ uint8_t __udivqi3(uint8_t a, uint8_t b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a / b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___udivqi3:
    cp      l
    jr      c, ___udivqi3_zero  ; a < b
#ifdef __OPTIMIZE_SIZE__
    ; A = remainder, D = dividend, then quotient
    ld      d, a
    xor     a
    ld      b, #4
___udivqi3_loop:
    sla     d
    rla
    cp      l
    jr      c, ___udivqi3_0
    sub     l
    inc     d
___udivqi3_0:
    sla     d
    rla
    cp      l
    jr      c, ___udivqi3_1
    sub     l
    inc     d
___udivqi3_1:
    djnz    ___udivqi3_loop
    ld      a, d
    ret
#else
    ; A:D = a << 4, the state after four steps if no step subtracts. D collects
    ; the quotient inverted: the carry is set if a step did not subtract.
    ld      h, a
    rlca
    rlca
    rlca
    rlca
    ld      c, a
    or      #0x0F
    ld      d, a
    ld      a, c
    and     #0x0F
    cp      l
    jr      c, ___udivqi3_low4
    ; A = remainder, D = dividend
    ld      d, h
    xor     a
    rl      d
    rla
    sub     l
    jr      nc, ___udivqi3_0
    add     a, l
___udivqi3_0:
    rl      d
    rla
    sub     l
    jr      nc, ___udivqi3_1
    add     a, l
___udivqi3_1:
    rl      d
    rla
    sub     l
    jr      nc, ___udivqi3_2
    add     a, l
___udivqi3_2:
    rl      d
    rla
    sub     l
    jr      nc, ___udivqi3_3
    add     a, l
___udivqi3_3:
___udivqi3_low4:
    rl      d
    rla
    sub     l
    jr      nc, ___udivqi3_4
    add     a, l
___udivqi3_4:
    rl      d
    rla
    sub     l
    jr      nc, ___udivqi3_5
    add     a, l
___udivqi3_5:
    rl      d
    rla
    sub     l
    jr      nc, ___udivqi3_6
    add     a, l
___udivqi3_6:
    rl      d
    rla
    sub     l
    jr      nc, ___udivqi3_7
    add     a, l
___udivqi3_7:
    rl      d
    ld      a, d
    cpl
    ret
#endif
___udivqi3_zero:
    xor     a
    ret
