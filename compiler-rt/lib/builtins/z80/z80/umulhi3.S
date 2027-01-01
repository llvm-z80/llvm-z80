; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___umulhi3
;===------------------------------------------------------------------------===;
;@ uint16_t __umulhi3(uint16_t a, uint16_t b)
;@     ensures
;@         result == ((uint32_t)a * b) >> 16;
;@         HL == (uint16_t)(a * b);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___umulhi3:
    ld      a, h
    or      a
    ld      a, l
    jr      z, ___umulhi3_small
    ex      de, hl
    ld      a, h
    or      a
    ld      a, l
    jr      nz, ___umulhi3_big
___umulhi3_small:
    call    ___umulhi3_byte
    ld      d, #0
    ld      e, a
    ret
___umulhi3_big:
    ; (DE * H << 8) + DE * L
    ld      c, l
    ld      a, h
    call    ___umulhi3_byte
    ld      b, a
    push    hl
    ld      a, c
    call    ___umulhi3_byte
    pop     de
    ld      c, a
    ld      a, h
    add     a, e
    ld      h, a
    ld      a, c
    adc     a, d
    ld      e, a
    ld      d, b
    ret     nc
    inc     d
    ret
; A:HL = DE * A, one bit of A at a time from the top. The product shifts into A
; as the multiplier shifts out. BC and DE are kept.
___umulhi3_byte:
    ld      hl, #0
    cp      #16
    jr      nc, ___umulhi3_byte8
    ; Below 16, four steps are enough.
    add     a, a
    add     a, a
    add     a, a
    add     a, a
    jr      ___umulhi3_low4
___umulhi3_byte8:
#ifdef __OPTIMIZE_SIZE__
    ; Run the four steps below twice.
    call    ___umulhi3_low4
#else
    add     a, a
    jr      nc, ___umulhi3_0
    ld      h, d
    ld      l, e
___umulhi3_0:
    add     hl, hl
    rla
    jr      nc, ___umulhi3_1
    add     hl, de
    adc     a, #0
___umulhi3_1:
    add     hl, hl
    rla
    jr      nc, ___umulhi3_2
    add     hl, de
    adc     a, #0
___umulhi3_2:
    add     hl, hl
    rla
    jr      nc, ___umulhi3_3
    add     hl, de
    adc     a, #0
___umulhi3_3:
#endif
___umulhi3_low4:
    add     hl, hl
    rla
    jr      nc, ___umulhi3_4
    add     hl, de
    adc     a, #0
___umulhi3_4:
    add     hl, hl
    rla
    jr      nc, ___umulhi3_5
    add     hl, de
    adc     a, #0
___umulhi3_5:
    add     hl, hl
    rla
    jr      nc, ___umulhi3_6
    add     hl, de
    adc     a, #0
___umulhi3_6:
    add     hl, hl
    rla
    jr      nc, ___umulhi3_7
    add     hl, de
    adc     a, #0
___umulhi3_7:
    ret
