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
    cp      e
    jr      c, ___udivqi3_zero  ; a < b
#ifdef __OPTIMIZE_SIZE__
    ; A = remainder, D = dividend, then quotient
    ld      d, a
    xor     a
    ld      b, #4
___udivqi3_loop:
    sla     d
    rla
    cp      e
    jr      c, ___udivqi3_0
    sub     e
    inc     d
___udivqi3_0:
    sla     d
    rla
    cp      e
    jr      c, ___udivqi3_1
    sub     e
    inc     d
___udivqi3_1:
    dec     b
    jr      nz, ___udivqi3_loop
    ld      a, d
    ret
#else
    ; H:L = a << 4, the state after four steps if no step subtracts
    ld      d, a
    swap    a
    ld      h, a
    and     #0xF0
    ld      l, a
    xor     h
    ld      h, a
    cp      e
    jr      c, ___udivqi3_low4
    ; H = remainder, L = dividend, then quotient
    ld      h, #0
    ld      l, d
    add     hl, hl
    ld      a, h
    sub     e
    jr      c, ___udivqi3_0
    ld      h, a
    inc     l
___udivqi3_0:
    add     hl, hl
    ld      a, h
    sub     e
    jr      c, ___udivqi3_1
    ld      h, a
    inc     l
___udivqi3_1:
    add     hl, hl
    ld      a, h
    sub     e
    jr      c, ___udivqi3_2
    ld      h, a
    inc     l
___udivqi3_2:
    add     hl, hl
    ld      a, h
    sub     e
    jr      c, ___udivqi3_3
    ld      h, a
    inc     l
___udivqi3_3:
___udivqi3_low4:
    add     hl, hl
    ld      a, h
    sub     e
    jr      c, ___udivqi3_4
    ld      h, a
    inc     l
___udivqi3_4:
    add     hl, hl
    ld      a, h
    sub     e
    jr      c, ___udivqi3_5
    ld      h, a
    inc     l
___udivqi3_5:
    add     hl, hl
    ld      a, h
    sub     e
    jr      c, ___udivqi3_6
    ld      h, a
    inc     l
___udivqi3_6:
    add     hl, hl
    ld      a, h
    sub     e
    jr      c, ___udivqi3_7
    ld      h, a
    inc     l
___udivqi3_7:
    ld      a, l
    ret
#endif
___udivqi3_zero:
    xor     a
    ret
