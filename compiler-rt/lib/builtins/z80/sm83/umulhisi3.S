; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___umulhisi3
;===------------------------------------------------------------------------===;
;@ uint32_t __umulhisi3(uint16_t a, uint16_t b)
;@     ensures
;@         result == (uint32_t)a * b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___umulhisi3:
    ld      a, d
    or      a
    ld      a, e
    jr      z, ___umulhisi3_small
    ld      a, b
    or      a
    jr      nz, ___umulhisi3_big
    ld      a, c            ; b < 256: multiply a by b instead
    ld      b, d
    ld      c, e
___umulhisi3_small:
    call    ___umulhisi3_byte
    ld      d, #0
    ld      e, a
    ld      b, h
    ld      c, l
    ret
___umulhisi3_big:
    ; (BC * D << 8) + BC * E
    ld      a, d
    call    ___umulhisi3_byte
    ld      d, a
    push    hl
    ld      a, e
    call    ___umulhisi3_byte
    ld      c, l
    ld      e, a
    ld      a, h
    pop     hl
    add     a, l
    ld      b, a
    ld      a, e
    adc     a, h
    ld      e, a
    ret     nc
    inc     d
    ret
; A:HL = BC * A, one bit of A at a time from the top. The product shifts into A
; as the multiplier shifts out. DE is kept.
___umulhisi3_byte:
    ld      hl, #0
    cp      #16
    jr      nc, ___umulhisi3_byte8
    ; Below 16, four steps are enough.
    swap    a
    jr      ___umulhisi3_low4
___umulhisi3_byte8:
#ifdef __OPTIMIZE_SIZE__
    ; Run the four steps below twice.
    call    ___umulhisi3_low4
#else
    add     a, a
    jr      nc, ___umulhisi3_0
    ld      h, b
    ld      l, c
___umulhisi3_0:
    add     hl, hl
    rla
    jr      nc, ___umulhisi3_1
    add     hl, bc
    adc     a, #0
___umulhisi3_1:
    add     hl, hl
    rla
    jr      nc, ___umulhisi3_2
    add     hl, bc
    adc     a, #0
___umulhisi3_2:
    add     hl, hl
    rla
    jr      nc, ___umulhisi3_3
    add     hl, bc
    adc     a, #0
___umulhisi3_3:
#endif
___umulhisi3_low4:
    add     hl, hl
    rla
    jr      nc, ___umulhisi3_4
    add     hl, bc
    adc     a, #0
___umulhisi3_4:
    add     hl, hl
    rla
    jr      nc, ___umulhisi3_5
    add     hl, bc
    adc     a, #0
___umulhisi3_5:
    add     hl, hl
    rla
    jr      nc, ___umulhisi3_6
    add     hl, bc
    adc     a, #0
___umulhisi3_6:
    add     hl, hl
    rla
    jr      nc, ___umulhisi3_7
    add     hl, bc
    adc     a, #0
___umulhisi3_7:
    ret
